#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>

//==============================================================================
/**
    NuLevel v1.0.0 — vocal gain rider. "NuLevel by Nu Legacy", NuWorld Inc.

    Continuously measures the incoming vocal (short-window RMS detector,
    ~30 ms) and rides a smoothed gain toward TARGET LEVEL. The ride gain
    is hard-limited by the RANGE window intersected with the MIN/MAX
    limits. RIDE SPEED selects genuinely different gain-smoothing time
    constants (Slow 1000 ms / Medium 250 ms / Fast 50 ms). Gain is applied
    per-sample from the smoothed dB value — no zipper noise. OUTPUT is a
    final trim after the ride. No lookahead: latency is 0 samples.
    Bypass is bit-exact (samples pass untouched).

    The processor also keeps a scrolling trace history (input peak +
    applied ride gain per ~10 ms hop) that the editor draws as the GAIN
    TRACE: silver waveform, dashed TARGET line, gold ride curve. The
    editor's fader and RIDE readout read getCurrentRideDb(), i.e. the
    exact gain value the audio thread is applying at that moment.
*/
class NuLevelProcessor : public juce::AudioProcessor
{
public:
    NuLevelProcessor();
    ~NuLevelProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NuLevel"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getLatencySamples() const { return 0; } // no lookahead, by design

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;

    std::atomic<float>* targetParam  = nullptr; // dBFS the rider aims at
    std::atomic<float>* rangeParam   = nullptr; // +/- dB window
    std::atomic<float>* rangeMinParam = nullptr; // dB, most pull-down allowed
    std::atomic<float>* rangeMaxParam = nullptr; // dB, most lift allowed
    std::atomic<float>* speedParam   = nullptr; // choice 0 Slow / 1 Medium / 2 Fast
    std::atomic<float>* outputParam  = nullptr; // dB trim after the ride
    std::atomic<float>* rideOnParam  = nullptr; // bool
    std::atomic<float>* bypassParam  = nullptr; // bool

    bool isBypassed() const { return bypassParam != nullptr && *bypassParam > 0.5f; }
    bool isRideOn() const { return rideOnParam != nullptr && *rideOnParam > 0.5f; }

    float getInPeak (int ch) const { return inPeaks[(size_t) juce::jlimit (0, 1, ch)].load(); }
    float getOutPeak (int ch) const { return outPeaks[(size_t) juce::jlimit (0, 1, ch)].load(); }
    float getOutPeakHoldDb() const { return outPeakHoldDb.load(); }
    void resetOutPeakHold() { outPeakHoldDb.store (-120.0f); }

    // The exact ride gain (dB) the audio thread is applying right now.
    float getCurrentRideDb() const { return currentRideDb.load(); }
    float getDetectedLevelDb() const { return detectedDb.load(); }
    double getSampleRate() const { return currentSampleRate; }

    // Trace history for the editor: kTraceLen hops, oldest..newest via
    // snapshotTrace(). wave = input peak (linear 0..1), gain = ride dB.
    static constexpr int kTraceLen = 512;
    void snapshotTrace (std::array<float, kTraceLen>& waveOut,
                        std::array<float, kTraceLen>& gainOut) const;
    int getTraceCount() const { return traceCount.load(); }

    // Effective clamp window for the ride gain, given current params.
    void getEffectiveLimits (float& loDb, float& hiDb) const;

private:
    double currentSampleRate = 48000.0;

    // Detector + ride state (audio thread only).
    double detectorEnv = 0.0;     // mean-square envelope
    double rideGainDb = 0.0;      // smoothed ride gain, dB
    double outTrimLin = 1.0;      // smoothed output trim, linear

    // Gap-freeze state (Duke requirement 6): when the detector falls
    // >1 dB below its held peak (a phrase ending), the desired gain
    // latches at its phrase-end value so the ride holds through the gap
    // instead of chasing the decaying detector up toward the cap.
    double detPeakDb = -120.0;        // held detector peak
    double detSlowDb = -120.0;        // 12 ms smoothed detector (stability)
    double frozenDesiredDb = 0.0;     // latched desired gain while frozen
    double frozenCandidateDb = 0.0;   // desired at the phrase level (pre-latch)
    bool gainFrozen = false;

    std::array<std::atomic<float>, 2> inPeaks { 0.0f, 0.0f };
    std::array<std::atomic<float>, 2> outPeaks { 0.0f, 0.0f };
    std::atomic<float> outPeakHoldDb { -120.0f };
    std::atomic<float> currentRideDb { 0.0f };
    std::atomic<float> detectedDb { -120.0f };

    // Trace ring buffer (written on audio thread, read on message thread).
    std::array<std::atomic<float>, kTraceLen> traceWave {};
    std::array<std::atomic<float>, kTraceLen> traceGain {};
    std::atomic<int> traceWrite { 0 };
    std::atomic<int> traceCount { 0 };
    int traceHopCounter = 0;
    float traceBlockPeak = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuLevelProcessor)
};
