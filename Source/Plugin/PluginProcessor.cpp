// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sunmaster;

namespace ids
{
const juce::String amount { "amount" }, smoothing { "smoothing" }, boost { "maxBoost" }, cut { "maxCut" },
                   lowLimit { "lowLimit" }, highLimit { "highLimit" }, phase { "phase" },
                   learn { "learn" }, outGain { "outGain" }, matchOn { "matchOn" };
}

//==============================================================================
// Background thread: analysis of the incoming audio, reference loading, filter design.
class SunMasterProcessor::Worker : public juce::Thread
{
public:
    explicit Worker (SunMasterProcessor& o) : juce::Thread ("SunMaster worker"), owner (o)
    {
        formats.registerBasicFormats(); // WAV, AIFF, FLAC, OGG, MP3 (+ AAC/M4A via CoreAudio on macOS, WMF on Windows)
        startThread();
    }

    ~Worker() override { stopThread (5000); }

    void run() override
    {
        double lastRate = 0;
        int sourcePublished = 0;
        auto lastPublish = juce::Time::getMillisecondCounter();

        while (! threadShouldExit())
        {
            wait (20);
            auto& o = owner;

            // --- reference file requests
            juce::File toLoad;
            { const juce::ScopedLock l (o.dataLock); std::swap (toLoad, o.pendingReferenceFile); }
            if (toLoad != juce::File()) analyseReference (toLoad);

            // --- (re)start the source accumulator when needed
            const double sr = o.currentSampleRate.load();
            bool cleared;
            { const juce::ScopedLock l (o.dataLock); cleared = o.sourceCleared; o.sourceCleared = false; }
            if (sr > 0 && (sr != lastRate || cleared))
            {
                lastRate = sr;
                accumulator.reset (sr);
                sourcePublished = 0;
                o.analysedSeconds = 0;
                // consume stale samples from the tap
                const int stale = o.fifo.getNumReady();
                o.fifo.finishedRead (stale);
            }

            // --- drain the tap into the accumulator
            int s1, n1, s2, n2;
            o.fifo.prepareToRead (o.fifo.getNumReady(), s1, n1, s2, n2);
            if (sr > 0)
            {
                if (n1 > 0) accumulator.push (o.fifoData.data() + s1, n1);
                if (n2 > 0) accumulator.push (o.fifoData.data() + s2, n2);
            }
            o.fifo.finishedRead (n1 + n2);
            o.analysedSeconds = sr > 0 ? accumulator.framesAccumulated() * (accumulator.sampleRate() > 0 ? 4096.0 / sr : 0.0) : 0.0;

            // --- publish source signature twice a second while it keeps growing
            const auto now = juce::Time::getMillisecondCounter();
            if (now - lastPublish > 500 && accumulator.framesAccumulated() != sourcePublished)
            {
                lastPublish = now;
                sourcePublished = accumulator.framesAccumulated();
                const auto sig = accumulator.signature (1.0f / 6.0f);
                const juce::ScopedLock l (o.dataLock);
                o.source = sig;
                ++o.sourceVersion;
            }
            if (cleared)
            {
                const juce::ScopedLock l (o.dataLock);
                o.source = Signature();
                ++o.sourceVersion;
            }

            rebuildFilterIfNeeded();
        }
    }

private:
    void analyseReference (const juce::File& file)
    {
        auto& o = owner;
        o.refStatus = RefStatus::loading;
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0)
        {
            o.refStatus = RefStatus::failed;
            const juce::ScopedLock l (o.dataLock);
            o.referenceName = file.getFileName() + " (unsupported or unreadable)";
            return;
        }

        SpectrumAccumulator acc (8192);
        acc.reset (reader->sampleRate);
        const int block = 1 << 16, chans = (int) juce::jmin (2u, reader->numChannels);
        juce::AudioBuffer<float> buf (chans, block);
        std::vector<float> mono ((size_t) block);
        for (juce::int64 pos = 0; pos < reader->lengthInSamples && ! threadShouldExit(); pos += block)
        {
            const int n = (int) juce::jmin ((juce::int64) block, reader->lengthInSamples - pos);
            reader->read (&buf, 0, n, pos, true, chans > 1);
            for (int i = 0; i < n; ++i)
            {
                float v = 0;
                for (int c = 0; c < chans; ++c) v += buf.getReadPointer (c)[i];
                mono[(size_t) i] = v / (float) chans;
            }
            acc.push (mono.data(), n);
        }
        if (threadShouldExit()) return;

        const auto sig = acc.signature (1.0f / 6.0f);
        const juce::ScopedLock l (o.dataLock);
        o.reference = sig;
        o.referenceName = sig.valid ? file.getFileName() : file.getFileName() + " (silent?)";
        ++o.referenceVersion;
        o.refStatus = sig.valid ? RefStatus::ready : RefStatus::failed;
    }

    MatchSettings currentSettings() const
    {
        auto& a = owner.apvts;
        MatchSettings s;
        s.sampleRate   = owner.currentSampleRate.load();
        s.firLength    = defaultFirLength (s.sampleRate);
        s.amount       = a.getRawParameterValue (ids::amount)->load() / 100.0f;
        s.smoothingOct = a.getRawParameterValue (ids::smoothing)->load();
        s.maxBoostDb   = a.getRawParameterValue (ids::boost)->load();
        s.maxCutDb     = a.getRawParameterValue (ids::cut)->load();
        s.lowLimitHz   = a.getRawParameterValue (ids::lowLimit)->load();
        s.highLimitHz  = a.getRawParameterValue (ids::highLimit)->load();
        s.linearPhase  = a.getRawParameterValue (ids::phase)->load() < 0.5f;
        return s;
    }

    static bool same (const MatchSettings& a, const MatchSettings& b)
    {
        return a.sampleRate == b.sampleRate && a.firLength == b.firLength && a.amount == b.amount
            && a.smoothingOct == b.smoothingOct && a.maxBoostDb == b.maxBoostDb && a.maxCutDb == b.maxCutDb
            && a.lowLimitHz == b.lowLimitHz && a.highLimitHz == b.highLimitHz && a.linearPhase == b.linearPhase;
    }

    void rebuildFilterIfNeeded()
    {
        auto& o = owner;
        const auto s = currentSettings();
        if (s.sampleRate <= 0) return;

        Signature ref, src;
        std::vector<ManualBand> bands;
        int rv, sv, mv;
        {
            const juce::ScopedLock l (o.dataLock);
            ref = o.reference; src = o.source; rv = o.referenceVersion; sv = o.sourceVersion;
            bands = o.manualBands; mv = o.manualVersion;
        }
        const bool on = o.apvts.getRawParameterValue (ids::matchOn)->load() > 0.5f;
        if (haveBuilt && same (s, lastSettings) && rv == lastRefVersion && sv == lastSrcVersion && mv == lastManualVersion && on == lastOn) return;
        haveBuilt = true; lastOn = on; lastSettings = s; lastRefVersion = rv; lastSrcVersion = sv; lastManualVersion = mv;

        const auto autoCorr = computeCorrectionDb (ref, src, s);
        const auto manual = manualCurveDb (bands);
        auto corr = autoCorr;
        for (size_t i = 0; i < corr.size(); ++i) corr[i] = juce::jlimit (-30.0f, 30.0f, corr[i] + manual[i]);
        // "Match off" (A/B) keeps the curve for display but runs a neutral filter, so latency stays constant
        const auto fir = designFir (on ? corr : std::array<float, Signature::numPoints> {}, s);
        { const juce::ScopedLock l (o.dataLock); o.correction = corr; o.autoCorrection = autoCorr; }

        juce::AudioBuffer<float> ir (1, (int) fir.size());
        ir.copyFrom (0, 0, fir.data(), (int) fir.size());
        o.convolution.loadImpulseResponse (std::move (ir), s.sampleRate, juce::dsp::Convolution::Stereo::no,
                                           juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);

        const int latency = sunmaster::filterLatency (s);
        if (latency != o.reportedLatency.load()) { o.wantedLatency = latency; o.triggerAsyncUpdate(); }
    }

    SunMasterProcessor& owner;
    juce::AudioFormatManager formats;
    SpectrumAccumulator accumulator { 8192 };
    MatchSettings lastSettings;
    bool haveBuilt = false, lastOn = true;
    int lastRefVersion = -1, lastSrcVersion = -1, lastManualVersion = -1;
};

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout SunMasterProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    using A = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<F> (juce::ParameterID { ids::amount, 1 }, "Amount", R (0.f, 100.f, 0.1f), 100.f, A().withLabel ("%")));
    l.add (std::make_unique<F> (juce::ParameterID { ids::smoothing, 1 }, "Smoothing", R (0.05f, 1.f, 0.01f, 0.6f), 0.33f, A().withLabel ("oct")));
    l.add (std::make_unique<F> (juce::ParameterID { ids::boost, 1 }, "Max boost", R (0.f, 18.f, 0.1f), 9.f, A().withLabel ("dB")));
    l.add (std::make_unique<F> (juce::ParameterID { ids::cut, 1 }, "Max cut", R (0.f, 18.f, 0.1f), 9.f, A().withLabel ("dB")));
    l.add (std::make_unique<F> (juce::ParameterID { ids::lowLimit, 1 }, "Low limit", R (20.f, 500.f, 1.f, 0.4f), 30.f, A().withLabel ("Hz")));
    l.add (std::make_unique<F> (juce::ParameterID { ids::highLimit, 1 }, "High limit", R (2000.f, 20000.f, 10.f, 0.5f), 18000.f, A().withLabel ("Hz")));
    l.add (std::make_unique<F> (juce::ParameterID { ids::outGain, 1 }, "Output gain", R (-12.f, 12.f, 0.1f), 0.f, A().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::phase, 1 }, "Phase", juce::StringArray { "Linear", "Minimum" }, 0));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::learn, 1 }, "Learn", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::matchOn, 1 }, "Match on", true));
    return l;
}

SunMasterProcessor::SunMasterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    learnParam = apvts.getRawParameterValue (ids::learn);
    outGainParam = apvts.getRawParameterValue (ids::outGain);
    worker = std::make_unique<Worker> (*this);
}

SunMasterProcessor::~SunMasterProcessor()
{
    cancelPendingUpdate();
    worker.reset();
}

bool SunMasterProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && out == l.getMainInputChannelSet();
}

void SunMasterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    monoScratch.assign ((size_t) juce::jmax (samplesPerBlock, 1), 0.f);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };
    convolution.prepare (spec);

    // start from a neutral filter so the plugin is transparent until the worker delivers the real one
    MatchSettings s;
    s.sampleRate = sampleRate;
    s.firLength = defaultFirLength (sampleRate);
    s.linearPhase = apvts.getRawParameterValue (ids::phase)->load() < 0.5f;
    const auto flat = designFir ({}, s);
    juce::AudioBuffer<float> ir (1, (int) flat.size());
    ir.copyFrom (0, 0, flat.data(), (int) flat.size());
    convolution.loadImpulseResponse (std::move (ir), sampleRate, juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    reportedLatency = wantedLatency = sunmaster::filterLatency (s);
    setLatencySamples (reportedLatency.load());

    outGain.reset (sampleRate, 0.05);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outGainParam->load()));
}

void SunMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples(), numCh = buffer.getNumChannels();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, numSamples);

    // visual feedback: input peak and live-spectrum ring buffer
    {
        float peak = 0.f;
        int pos = liveInPos.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            float m = 0.f;
            for (int c = 0; c < numCh; ++c) { const float v = buffer.getReadPointer (c)[i]; m += v; peak = juce::jmax (peak, std::abs (v)); }
            liveIn[(size_t) (pos++ & (liveSize - 1))] = m / (float) juce::jmax (1, numCh);
        }
        liveInPos.store (pos, std::memory_order_release);
        if (peak > inPeak.load (std::memory_order_relaxed)) inPeak.store (peak, std::memory_order_relaxed);
    }

    // tap: mono sum of the *input* goes to the analyser while Learn is on
    if (learnParam->load() > 0.5f && numCh > 0)
        for (int start = 0; start < numSamples; start += (int) monoScratch.size())
        {
            const int n = juce::jmin ((int) monoScratch.size(), numSamples - start);
            for (int i = 0; i < n; ++i)
            {
                float v = 0;
                for (int c = 0; c < numCh; ++c) v += buffer.getReadPointer (c)[start + i];
                monoScratch[(size_t) i] = v / (float) numCh;
            }
            int s1, n1, s2, n2;
            fifo.prepareToWrite (n, s1, n1, s2, n2);
            if (n1 > 0) std::copy_n (monoScratch.data(), n1, fifoData.data() + s1);
            if (n2 > 0) std::copy_n (monoScratch.data() + n1, n2, fifoData.data() + s2);
            fifo.finishedWrite (n1 + n2);
        }

    juce::dsp::AudioBlock<float> block (buffer);
    convolution.process (juce::dsp::ProcessContextReplacing<float> (block));

    outGain.setTargetValue (juce::Decibels::decibelsToGain (outGainParam->load()));
    if (outGain.isSmoothing())
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = outGain.getNextValue();
            for (int c = 0; c < numCh; ++c) buffer.getWritePointer (c)[i] *= g;
        }
    else
        buffer.applyGain (outGain.getTargetValue());

    {
        float peak = 0.f;
        int pos = liveOutPos.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            float m = 0.f;
            for (int c = 0; c < numCh; ++c) { const float v = buffer.getReadPointer (c)[i]; m += v; peak = juce::jmax (peak, std::abs (v)); }
            liveOut[(size_t) (pos++ & (liveSize - 1))] = m / (float) juce::jmax (1, numCh);
        }
        liveOutPos.store (pos, std::memory_order_release);
        if (peak > outPeak.load (std::memory_order_relaxed)) outPeak.store (peak, std::memory_order_relaxed);
    }
}

void SunMasterProcessor::copyLive (bool output, float* dest) const
{
    const auto& ring = output ? liveOut : liveIn;
    const int pos = (output ? liveOutPos : liveInPos).load (std::memory_order_acquire);
    for (int i = 0; i < liveSize; ++i) dest[i] = ring[(size_t) ((pos + i) & (liveSize - 1))];
}

void SunMasterProcessor::handleAsyncUpdate()
{
    reportedLatency = wantedLatency.load();
    setLatencySamples (reportedLatency.load());
}

//==============================================================================
void SunMasterProcessor::loadReferenceFile (const juce::File& f)
{
    refStatus = RefStatus::loading;
    { const juce::ScopedLock l (dataLock); pendingReferenceFile = f; }
}

void SunMasterProcessor::clearReference()
{
    refStatus = RefStatus::none;
    const juce::ScopedLock l (dataLock);
    reference = Signature(); referenceName = {}; ++referenceVersion;
}

void SunMasterProcessor::clearSource()
{
    const juce::ScopedLock l (dataLock);
    sourceCleared = true;
}

Signature SunMasterProcessor::getReference() const { const juce::ScopedLock l (dataLock); return reference; }
Signature SunMasterProcessor::getSource() const { const juce::ScopedLock l (dataLock); return source; }
std::array<float, Signature::numPoints> SunMasterProcessor::getCorrection() const { const juce::ScopedLock l (dataLock); return correction; }
std::array<float, Signature::numPoints> SunMasterProcessor::getAutoCorrection() const { const juce::ScopedLock l (dataLock); return autoCorrection; }
std::vector<ManualBand> SunMasterProcessor::getManualBands() const { const juce::ScopedLock l (dataLock); return manualBands; }

void SunMasterProcessor::setManualBands (const std::vector<ManualBand>& bands)
{
    const juce::ScopedLock l (dataLock);
    manualBands = bands;
    if ((int) manualBands.size() > maxManualBands) manualBands.resize ((size_t) maxManualBands);
    ++manualVersion;
}

juce::String SunMasterProcessor::getReferenceName() const { const juce::ScopedLock l (dataLock); return referenceName; }

//==============================================================================
static void storeSignature (juce::ValueTree& t, const juce::Identifier& id, const Signature& s)
{
    if (s.valid) t.setProperty (id, juce::var (juce::MemoryBlock (s.dB.data(), sizeof (float) * s.dB.size())), nullptr);
}

static Signature loadSignature (const juce::ValueTree& t, const juce::Identifier& id)
{
    Signature s;
    if (auto* mb = t.getProperty (id).getBinaryData(); mb != nullptr && mb->getSize() == sizeof (float) * s.dB.size())
    {
        std::memcpy (s.dB.data(), mb->getData(), mb->getSize());
        s.valid = true;
    }
    return s;
}

void SunMasterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock l (dataLock);
        storeSignature (state, "refSig", reference);
        storeSignature (state, "srcSig", source);
        state.setProperty ("refName", referenceName, nullptr);
        juce::StringArray parts;
        for (auto& b : manualBands) parts.add (juce::String (b.freqHz) + "," + juce::String (b.gainDb) + "," + juce::String (b.widthOct));
        state.setProperty ("manualBands", parts.joinIntoString (";"), nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void SunMasterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            {
                const juce::ScopedLock l (dataLock);
                reference = loadSignature (state, "refSig");
                source = loadSignature (state, "srcSig");
                referenceName = state.getProperty ("refName").toString();
                manualBands.clear();
                for (auto& part : juce::StringArray::fromTokens (state.getProperty ("manualBands").toString(), ";", ""))
                {
                    auto f = juce::StringArray::fromTokens (part, ",", "");
                    if (f.size() == 3 && (int) manualBands.size() < maxManualBands)
                        manualBands.push_back ({ f[0].getFloatValue(), juce::jlimit (-maxManualGainDb, maxManualGainDb, f[1].getFloatValue()),
                                                 juce::jlimit (0.25f, 4.0f, f[2].getFloatValue()) });
                }
                ++manualVersion;
                ++referenceVersion; ++sourceVersion;
            }
            refStatus = reference.valid ? RefStatus::ready : RefStatus::none;
            apvts.replaceState (state);
        }
}

juce::AudioProcessorEditor* SunMasterProcessor::createEditor() { return new SunMasterEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SunMasterProcessor(); }
