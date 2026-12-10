#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NuLevelProcessor::createParameterLayout()
{
    using P = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using B = juce::AudioParameterBool;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto dbText = [] (float v, int) { return juce::String (v, 1) + " dB"; };
    auto rangeText = [] (float v, int) { return "+/- " + juce::String (v, 0) + " dB"; };
    auto minText = [] (float v, int) { return juce::String (v, 1) + " dB"; };
    auto maxText = [] (float v, int) { return "+" + juce::String (v, 1) + " dB"; };

    params.push_back (std::make_unique<P> ("target", "Target Level",
        juce::NormalisableRange<float> (-40.0f, -6.0f, 0.1f), -18.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));
    params.push_back (std::make_unique<P> ("range", "Range",
        juce::NormalisableRange<float> (0.0f, 12.0f, 0.5f), 6.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (rangeText)));
    params.push_back (std::make_unique<P> ("rangeMin", "Range Min",
        juce::NormalisableRange<float> (-12.0f, 0.0f, 0.5f), -6.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (minText)));
    params.push_back (std::make_unique<P> ("rangeMax", "Range Max",
        juce::NormalisableRange<float> (0.0f, 12.0f, 0.5f), 6.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (maxText)));
    params.push_back (std::make_unique<C> ("speed", "Ride Speed",
        juce::StringArray { "Slow", "Medium", "Fast" }, 1));
    params.push_back (std::make_unique<P> ("output", "Output",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));
    params.push_back (std::make_unique<B> ("rideOn", "Ride On", true));
    params.push_back (std::make_unique<B> ("bypass", "Bypass", false));
    return { params.begin(), params.end() };
}

NuLevelProcessor::NuLevelProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "NuLevelParams", createParameterLayout())
{
    targetParam   = parameters.getRawParameterValue ("target");
    rangeParam    = parameters.getRawParameterValue ("range");
    rangeMinParam = parameters.getRawParameterValue ("rangeMin");
    rangeMaxParam = parameters.getRawParameterValue ("rangeMax");
    speedParam    = parameters.getRawParameterValue ("speed");
    outputParam   = parameters.getRawParameterValue ("output");
    rideOnParam   = parameters.getRawParameterValue ("rideOn");
    bypassParam   = parameters.getRawParameterValue ("bypass");
}

bool NuLevelProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && out == juce::AudioChannelSet::stereo();
}

void NuLevelProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    detectorEnv = 0.0;
    rideGainDb = 0.0;
    detPeakDb = -120.0;
    detSlowDb = -120.0;
    frozenDesiredDb = 0.0;
    frozenCandidateDb = 0.0;
    gainFrozen = false;
    outTrimLin = juce::Decibels::decibelsToGain ((double) *outputParam);
    traceWrite.store (0);
    traceCount.store (0);
    traceHopCounter = 0;
    traceBlockPeak = 0.0f;
    outPeakHoldDb.store (-120.0f);
}

void NuLevelProcessor::getEffectiveLimits (float& loDb, float& hiDb) const
{
    const float range = rangeParam->load();
    loDb = juce::jmax (rangeMinParam->load(), -range);
    hiDb = juce::jmin (rangeMaxParam->load(), range);
    if (loDb > hiDb) { const float mid = 0.5f * (loDb + hiDb); loDb = hiDb = mid; }
}

void NuLevelProcessor::snapshotTrace (std::array<float, kTraceLen>& waveOut,
                                      std::array<float, kTraceLen>& gainOut) const
{
    const int count = juce::jmin (traceCount.load(), kTraceLen);
    const int w = traceWrite.load();
    for (int i = 0; i < kTraceLen; ++i)
    {
        if (i < kTraceLen - count) { waveOut[(size_t) i] = 0.0f; gainOut[(size_t) i] = 0.0f; continue; }
        const int idx = (w - count + (i - (kTraceLen - count)) + kTraceLen * 2) % kTraceLen;
        waveOut[(size_t) i] = traceWave[(size_t) idx].load();
        gainOut[(size_t) i] = traceGain[(size_t) idx].load();
    }
}

void NuLevelProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    // IN peaks always tracked (also in bypass, for the bench + meters).
    float inPk[2] = { 0.0f, 0.0f };
    for (int ch = 0; ch < numCh; ++ch)
    {
        auto* d = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            inPk[juce::jmin (1, ch)] = juce::jmax (inPk[juce::jmin (1, ch)], std::abs (d[i]));
    }
    inPeaks[0].store (inPk[0]); inPeaks[1].store (inPk[numCh > 1 ? 1 : 0]);

    if (isBypassed())
    {
        // True bypass: samples pass untouched (bench proves bit-exact).
        outPeaks[0].store (inPk[0]); outPeaks[1].store (inPk[numCh > 1 ? 1 : 0]);
        currentRideDb.store (0.0f);
        return;
    }

    const double sr = currentSampleRate;
    const double targetDb = *targetParam;
    float limLo, limHi;
    getEffectiveLimits (limLo, limHi);

    // Ride-speed time constants (seconds) — genuinely different responses.
    const int speedIdx = (int) *speedParam;
    const double rideTau = speedIdx == 0 ? 1.000 : (speedIdx == 2 ? 0.050 : 0.250);
    const double rideCoeff = 1.0 - std::exp (-1.0 / (rideTau * sr));
    // Detector: ~30 ms mean-square envelope — detection is fast (as on
    // classic vocal riders); the GENTLENESS lives in the ride-gain
    // smoothing above, whose three taus stay clearly separable.
    const double detCoeff = 1.0 - std::exp (-1.0 / (0.030 * sr));
    const double trimTarget = juce::Decibels::decibelsToGain ((double) *outputParam);
    const double trimCoeff = 1.0 - std::exp (-1.0 / (0.020 * sr));
    const bool rideOn = isRideOn();
    const int hop = juce::jmax (1, (int) (sr * 0.010)); // 10 ms trace hop

    float outPk[2] = { 0.0f, 0.0f };

    for (int i = 0; i < numSamples; ++i)
    {
        float l = buffer.getSample (0, i);
        float r = numCh > 1 ? buffer.getSample (1, i) : l;

        // Detector on the louder channel's energy (linked stereo ride).
        const double e = juce::jmax ((double) (l * l), (double) (r * r));
        detectorEnv += detCoeff * (e - detectorEnv);
        const double detDb = detectorEnv > 1.0e-9
            ? 10.0 * std::log10 (detectorEnv) : -120.0;

        // Detector peak + stability trackers for the gap freeze. The
        // stability tracker is fast (12 ms): during a true gap decay the
        // detector falls ~145 dB/s, so its lag stays ~1.7 dB and the
        // release below cannot fire mid-decay; once the detector settles
        // at a real new level the tracker converges within ~40 ms, keeping
        // the RIDE SPEED step-response separation intact.
        if (detDb > detPeakDb) detPeakDb = detDb;
        const double slowCoeff = 1.0 - std::exp (-1.0 / (0.012 * sr));
        detSlowDb += slowCoeff * (detDb - detSlowDb);

        // Desired gain. Under the noise gate the gain holds (silence and
        // breath gaps are never ridden up). GAP FREEZE (Duke req 6): when
        // the detector falls >1 dB below its held peak — a phrase ending —
        // the desired gain latches at its phrase-end value and stays
        // latched through the gap, instead of chasing the decaying
        // detector up toward the cap for ~300 ms. It releases when the
        // detector returns near the peak (next phrase at/above the old
        // level) or stabilises at a new above-gate level (a quieter next
        // phrase), so phrase-to-phrase the ride starts from the right gain.
        double desired = rideGainDb;
        if (rideOn)
        {
            const bool aboveGate = detDb > -55.0;
            if (gainFrozen)
            {
                desired = frozenDesiredDb;
                const bool backNearPeak = detDb > detPeakDb - 0.5;
                const bool stableNewLevel = aboveGate && std::abs (detDb - detSlowDb) < 0.4;
                if (backNearPeak || stableNewLevel)
                {
                    gainFrozen = false;
                    detPeakDb = detDb;
                    if (aboveGate)
                        desired = juce::jlimit ((double) limLo, (double) limHi, targetDb - detDb);
                }
            }
            else if (aboveGate)
            {
                desired = juce::jlimit ((double) limLo, (double) limHi, targetDb - detDb);
                if (detDb > detPeakDb - 0.3)
                    frozenCandidateDb = desired;
                if (detDb < detPeakDb - 1.0)
                {
                    gainFrozen = true;
                    frozenDesiredDb = frozenCandidateDb;
                    desired = frozenDesiredDb;
                }
            }
            else
            {
                // Below the gate and not frozen (e.g. cold-start silence):
                // hold, and let the peak tracker follow the floor so the
                // next phrase starts fresh.
                detPeakDb = detDb;
                desired = rideGainDb;
            }
        }
        else
        {
            desired = 0.0;
            gainFrozen = false;
            detPeakDb = detDb;
        }

        rideGainDb += rideCoeff * (desired - rideGainDb);
        rideGainDb = juce::jlimit ((double) limLo - 0.001, (double) limHi + 0.001, rideGainDb);
        outTrimLin += trimCoeff * (trimTarget - outTrimLin);

        const double g = juce::Decibels::decibelsToGain (rideGainDb) * outTrimLin;
        const float ol = (float) (l * g), orr = (float) (r * g);
        buffer.setSample (0, i, ol);
        if (numCh > 1) buffer.setSample (1, i, orr);
        outPk[0] = juce::jmax (outPk[0], std::abs (ol));
        outPk[1] = juce::jmax (outPk[1], std::abs (orr));

        // Trace history.
        traceBlockPeak = juce::jmax (traceBlockPeak, juce::jmax (std::abs (l), std::abs (r)));
        if (++traceHopCounter >= hop)
        {
            traceHopCounter = 0;
            const int w = traceWrite.load();
            traceWave[(size_t) w].store (traceBlockPeak);
            traceGain[(size_t) w].store ((float) rideGainDb);
            traceWrite.store ((w + 1) % kTraceLen);
            if (traceCount.load() < kTraceLen) traceCount.store (traceCount.load() + 1);
            traceBlockPeak = 0.0f;
        }
    }

    currentRideDb.store ((float) rideGainDb);
    detectedDb.store ((float) (detectorEnv > 1.0e-9 ? 10.0 * std::log10 (detectorEnv) : -120.0));
    outPeaks[0].store (outPk[0]); outPeaks[1].store (outPk[1]);
    const float pkDb = juce::Decibels::gainToDecibels (juce::jmax (outPk[0], outPk[1]), -120.0f);
    if (pkDb > outPeakHoldDb.load()) outPeakHoldDb.store (pkDb);
}

juce::AudioProcessorEditor* NuLevelProcessor::createEditor()
{
    return new NuLevelEditor (*this);
}

void NuLevelProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void NuLevelProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NuLevelProcessor();
}
