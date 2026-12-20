// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "MatchFilter.h"
#include "SpectrumAccumulator.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

/** Match-EQ mastering processor.
    1. A reference file is analysed once (long-term average spectrum).
    2. While "Learn" is on, the audio reaching the plugin is analysed the same way.
    3. A FIR filter that moves the project's spectrum towards the reference is designed
       on a background thread and run through a convolution engine. */
class SunMasterProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    SunMasterProcessor();
    ~SunMasterProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SunMaster Match"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor (message thread) ----
    enum class RefStatus { none, loading, ready, failed };

    void loadReferenceFile (const juce::File&);
    void clearReference();
    void clearSource();

    sunmaster::Signature getReference() const;
    sunmaster::Signature getSource() const;
    std::array<float, sunmaster::Signature::numPoints> getCorrection() const;     // automatic + manual, as applied
    std::array<float, sunmaster::Signature::numPoints> getAutoCorrection() const; // automatic match only

    std::vector<sunmaster::ManualBand> getManualBands() const;
    void setManualBands (const std::vector<sunmaster::ManualBand>&);
    juce::String getReferenceName() const;
    RefStatus getReferenceStatus() const { return refStatus.load(); }
    double getAnalysedSeconds() const { return analysedSeconds.load(); }

    // ---- visual feedback (audio thread writes, UI reads) ----
    static constexpr int liveSize = 4096;
    void copyLive (bool output, float* dest) const;     // last liveSize mono samples, oldest first
    float takeInputPeak()  { return inPeak.exchange (0.f); }
    float takeOutputPeak() { return outPeak.exchange (0.f); }

    juce::AudioProcessorValueTreeState apvts;

private:
    class Worker;
    void handleAsyncUpdate() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::dsp::Convolution convolution;
    std::unique_ptr<Worker> worker;

    // audio thread -> worker thread tap
    juce::AbstractFifo fifo { 1 << 18 };
    std::vector<float> fifoData = std::vector<float> (1 << 18);
    std::vector<float> monoScratch;

    std::array<float, liveSize> liveIn {}, liveOut {};
    std::atomic<int> liveInPos { 0 }, liveOutPos { 0 };
    std::atomic<float> inPeak { 0.f }, outPeak { 0.f };

    std::atomic<float>* learnParam = nullptr;
    std::atomic<float>* outGainParam = nullptr;
    std::atomic<int> reportedLatency { 0 }, wantedLatency { 0 };
    std::atomic<double> currentSampleRate { 0.0 };
    std::atomic<RefStatus> refStatus { RefStatus::none };
    std::atomic<double> analysedSeconds { 0.0 };

    mutable juce::CriticalSection dataLock; // guards the members below
    sunmaster::Signature reference, source;
    std::array<float, sunmaster::Signature::numPoints> correction {}, autoCorrection {};
    std::vector<sunmaster::ManualBand> manualBands;
    int manualVersion = 0;
    juce::String referenceName;
    int referenceVersion = 0, sourceVersion = 0;
    bool sourceCleared = false;
    juce::File pendingReferenceFile;

    juce::LinearSmoothedValue<float> outGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SunMasterProcessor)
};
