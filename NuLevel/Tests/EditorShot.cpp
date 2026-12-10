//==============================================================================
/** Renders the REAL NuLevel editor (from the built plugin code) to PNGs
    for the face pass:
      (a) live.png     — defaults, fed ~6 s of level-varying vocal-like
                         signal through the real processBlock first, so the
                         GAIN TRACE is full width, the ride curve is drawn,
                         and the fader/RIDE readout sit at the live gain.
      (b) bypassed.png — bypass engaged: face dark grey, glow and meter
                         lights out, only BYPASS lit gold.
    Usage: NuLevelShot <outDir> */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cmath>
#include <cstdio>

static void pumpLoop (int ms)
{
    if (auto* mm = juce::MessageManager::getInstance())
    {
        struct Stopper : juce::Timer
        {
            void timerCallback() override
            {
                stopTimer();
                if (auto* m = juce::MessageManager::getInstance()) m->stopDispatchLoop();
            }
        };
        Stopper stopper;
        stopper.startTimer (ms);
        mm->runDispatchLoop();
    }
}

static bool snap (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), false, 1.0f);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    if (! stream.openedOk()) return false;
    juce::PNGImageFormat png;
    return png.writeImageToStream (img, stream);
}

// Feed a level-varying "vocal" so the rider genuinely rides and the
// trace fills. Syllabic, like a real sung/spoken line: short bursts of
// pitched tone at widely varying levels, gaps between syllables, and
// occasional consonant noise bursts — so the engine's real per-hop peak
// history reads as a detailed, spiky vocal waveform (the earlier smooth
// sine-swell feed produced two smooth envelope humps, which misrepresented
// both the signal and the approved hero). Deterministic LCG, no rand().
static void feedVocal (NuLevelProcessor& p, double seconds)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    double phase = 0.0;
    const int total = (int) (seconds * 48000.0);

    unsigned int lcg = 123456789u;
    auto nextRand = [&lcg]() {
        lcg = lcg * 1664525u + 1013904223u;
        return (double) (lcg >> 8) / 16777216.0; // 0..1
    };

    double syllableUntil = 0.0, targetAmp = 0.0, amp = 0.0;
    double pitch = 220.0, noiseBurstUntil = -1.0;
    for (int pos = 0; pos < total; pos += 512)
    {
        int n = juce::jmin (512, total - pos);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i)
        {
            double t = (pos + i) / 48000.0;
            if (t >= syllableUntil)
            {
                // New syllable: 70-220 ms; ~22% are gaps (near silence),
                // the rest land anywhere from a whisper to near full scale.
                syllableUntil = t + 0.07 + nextRand() * 0.15;
                double r = nextRand();
                targetAmp = r < 0.22 ? 0.015 : 0.10 + nextRand() * 0.42;
                pitch = 170.0 + nextRand() * 130.0;
                if (nextRand() < 0.30) noiseBurstUntil = t + 0.02; // consonant
            }
            // Fast attack, softer release — sharp per-hop peaks.
            const double coeff = targetAmp > amp ? 0.35 : 0.045;
            amp += coeff * (targetAmp - amp);
            phase += 2.0 * juce::MathConstants<double>::pi * pitch / 48000.0;
            double s = std::sin (phase) * amp
                     + 0.35 * std::sin (phase * 2.0) * amp
                     + 0.15 * std::sin (phase * 3.0) * amp;
            if (t < noiseBurstUntil)
                s += (nextRand() * 2.0 - 1.0) * 0.30; // consonant burst
            // Within-syllable tremor so consecutive hops are not identical.
            s *= 0.85 + 0.15 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.3 * t);
            float sf = (float) juce::jlimit (-0.95, 0.95, s);
            buf.setSample (0, i, sf);
            buf.setSample (1, i, sf * 0.92f);
        }
        p.processBlock (buf, midi);
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: NuLevelShot <outDir>\n"); return 2; }
    juce::File dir (juce::String (argv[1]).unquoted());
    dir.createDirectory();

    NuLevelProcessor procLive, procBypass;
    for (auto* p : { &procLive, &procBypass })
    {
        p->setPlayConfigDetails (2, 2, 48000.0, 512);
        p->prepareToPlay (48000.0, 512);
    }
    feedVocal (procLive, 6.0);
    feedVocal (procBypass, 6.0);
    procBypass.bypassParam->store (1.0f);
    // One bypassed block so peaks/state settle into the bypassed readouts.
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        buf.clear();
        procBypass.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> edLive (procLive.createEditor());
    std::unique_ptr<juce::AudioProcessorEditor> edBypass (procBypass.createEditor());
    if (edLive == nullptr || edBypass == nullptr) { std::printf ("editor creation FAILED\n"); return 1; }
    edLive->setSize (1024, 640);
    edBypass->setSize (1024, 640);

    pumpLoop (900);

    bool okA = snap (*edLive, dir.getChildFile ("live.png"));
    bool okB = snap (*edBypass, dir.getChildFile ("bypassed.png"));
    std::printf ("shot live.png     %s  (ride %+.1f dB, trace hops %d)\n",
                 okA ? "OK" : "FAILED", procLive.getCurrentRideDb(), procLive.getTraceCount());
    std::printf ("shot bypassed.png %s  (bypassed %d)\n",
                 okB ? "OK" : "FAILED", procBypass.isBypassed() ? 1 : 0);
    return (okA && okB) ? 0 : 1;
}
