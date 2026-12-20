// Integration test: drives the real SunMasterProcessor (worker thread + convolution) headlessly.
#include "../Source/Plugin/PluginProcessor.h"
#include <random>

using namespace sunmaster;

static std::vector<float> shapedNoise (int n, unsigned seed, bool shaped)
{
    std::mt19937 rng (seed);
    std::normal_distribution<float> nd (0.f, 0.1f);
    std::vector<float> x ((size_t) n);
    // crude shaping: one-pole low-pass blend (tilts the spectrum) + a mid notch-ish via comb
    float lp = 0;
    for (auto& v : x)
    {
        const float w = nd (rng);
        lp += 0.15f * (w - lp);
        v = shaped ? 0.6f * lp * 3.0f + 0.4f * w : w;
    }
    return x;
}

static Signature analyse (const std::vector<float>& x, double sr)
{
    SpectrumAccumulator a (8192);
    a.reset (sr);
    a.push (x.data(), (int) x.size());
    return a.signature (1.0f / 6.0f);
}

static double distance (const Signature& a, const Signature& b, double lo, double hi)
{
    double off = 0, cnt = 0, err = 0;
    for (int i = 0; i < Signature::numPoints; ++i)
        if (auto f = Signature::freqAt (i); f >= lo && f <= hi) { off += a.dB[(size_t) i] - b.dB[(size_t) i]; ++cnt; }
    off /= cnt;
    for (int i = 0; i < Signature::numPoints; ++i)
        if (auto f = Signature::freqAt (i); f >= lo && f <= hi) err += std::abs (a.dB[(size_t) i] - b.dB[(size_t) i] - off);
    return err / cnt;
}

static std::vector<float> run (SunMasterProcessor& p, const std::vector<float>& in)
{
    std::vector<float> out (in.size());
    juce::MidiBuffer midi;
    for (size_t pos = 0; pos < in.size(); pos += 512)
    {
        const int n = (int) std::min<size_t> (512, in.size() - pos);
        juce::AudioBuffer<float> b (2, n);
        for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in.data() + pos, n);
        p.processBlock (b, midi);
        std::copy_n (b.getReadPointer (0), n, out.begin() + (long) pos);
    }
    return out;
}

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 44100;
    int failures = 0;
    auto check = [&] (bool ok, const char* msg) { if (! ok) { ++failures; std::printf ("FAIL: %s\n", msg); } else std::printf ("ok:   %s\n", msg); };

    // reference file on disk (WAV; MP3/FLAC share the same reader path)
    const auto refAudio = shapedNoise ((int) sr * 4, 11, true);
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sunmaster_ref_test.wav");
    file.deleteFile();
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), sr, 1, 24, {}, 0));
        juce::AudioBuffer<float> b (1, (int) refAudio.size());
        b.copyFrom (0, 0, refAudio.data(), (int) refAudio.size());
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    SunMasterProcessor p;
    p.prepareToPlay (sr, 512);
    p.loadReferenceFile (file);
    for (int i = 0; i < 100 && p.getReferenceStatus() != SunMasterProcessor::RefStatus::ready; ++i) pump (50);
    check (p.getReferenceStatus() == SunMasterProcessor::RefStatus::ready, "reference file analysed");

    // learn from a different (white) signal
    const auto projectAudio = shapedNoise ((int) sr * 4, 22, false);
    p.apvts.getParameter ("learn")->setValueNotifyingHost (1.0f);
    run (p, std::vector<float> (projectAudio.begin(), projectAudio.begin() + (int) sr * 3));
    for (int i = 0; i < 60 && ! p.getSource().valid; ++i) pump (50);
    check (p.getSource().valid, "project spectrum learned");
    p.apvts.getParameter ("learn")->setValueNotifyingHost (0.0f);

    // let the worker design + load the IR, and the latency report arrive
    pump (1500);
    check (p.getLatencySamples() == 2048, "linear-phase latency reported (2048)");

    const auto fresh = shapedNoise ((int) sr * 4, 33, false);
    run (p, std::vector<float> (sr * 1, 0.f)); // flush convolution
    auto out = run (p, fresh);
    out.erase (out.begin(), out.begin() + 8192);
    const auto refSig = analyse (refAudio, sr);
    const double before = distance (refSig, analyse (fresh, sr), 80, 15000);
    const double after = distance (refSig, analyse (out, sr), 80, 15000);
    std::printf ("      spectral distance to reference: %.2f dB -> %.2f dB\n", before, after);
    check (before > 3.0, "signals differ before matching");
    check (after < before * 0.4, "processor output is much closer to the reference");

    // state round trip keeps the signatures
    juce::MemoryBlock state;
    p.getStateInformation (state);
    SunMasterProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    check (q.getReference().valid && q.getSource().valid && q.getReferenceName() == p.getReferenceName(), "state save/restore");

    file.deleteFile();
    std::printf (failures ? "%d FAILURES\n" : "all plugin tests passed\n", failures);
    return failures ? 1 : 0;
}
