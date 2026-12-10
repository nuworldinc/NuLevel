//==============================================================================
/** NuLevel bench harness (Duke's verification). Instantiates the real
    processor headless and measures, on synthetic signals:
      1. Bypass is bit-exact.
      2. Loud vocal (-6 dBFS RMS) is pulled DOWN toward TARGET (-18).
      3. Quiet vocal (-30 dBFS RMS) is lifted UP toward TARGET, limited
         by the +6 dB default MAX (lands near -24, not -18).
      4. RANGE hard limit: with RANGE +/-2 dB the ride gain never leaves
         the window on a loud input.
      5. MIN/MAX limits: MAX +2 caps the lift of a quiet vocal.
      6. RIDE SPEED: step response times differ measurably
         Fast < Medium < Slow (time for ride gain to cover 63% of step).
      7. Smoothness: on a steady tone the per-sample gain change is tiny
         (no zipper): max sample-to-sample step of the implied gain.
      8. OUTPUT trim: RIDE OFF + OUTPUT +6 dB = +6 dB through.
      9. RIDE OFF at OUTPUT 0 = unity pass.
     10. Latency is 0 samples (no lookahead).
     11. Stability soak: silence + full-scale noise, finite & bounded.
    Exit code 0 = all pass. Prints one line per check with numbers.
*/
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    int failures = 0;
    void check (bool ok, const juce::String& name, const juce::String& detail = {})
    {
        std::printf ("%s  %s%s%s\n", ok ? "PASS" : "FAIL", name.toRawUTF8(),
                     detail.isEmpty() ? "" : "  -- ", detail.toRawUTF8());
        std::fflush (stdout);
        if (! ok) ++failures;
    }

    constexpr double SR = 48000.0;

    std::unique_ptr<NuLevelProcessor> makeProc()
    {
        auto p = std::make_unique<NuLevelProcessor>();
        p->setPlayConfigDetails (2, 2, SR, 512);
        p->prepareToPlay (SR, 512);
        return p;
    }

    // Render a constant-amplitude sine; return stereo samples.
    std::vector<std::array<float, 2>> renderSine (NuLevelProcessor& p, double seconds,
                                                  float amp, double freq = 1000.0)
    {
        int total = (int) (seconds * SR);
        std::vector<std::array<float, 2>> out ((size_t) total);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        double phase = 0.0;
        int pos = 0;
        while (pos < total)
        {
            int n = juce::jmin (512, total - pos);
            buf.setSize (2, n, false, false, true);
            for (int i = 0; i < n; ++i)
            {
                phase += 2.0 * juce::MathConstants<double>::pi * freq / SR;
                float s = (float) (std::sin (phase) * amp);
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < n; ++i)
                out[(size_t) (pos + i)] = { buf.getSample (0, i), buf.getSample (1, i) };
            pos += n;
        }
        return out;
    }

    double rmsDbOf (const std::vector<std::array<float, 2>>& x, double fromSec, double toSec)
    {
        int a = (int) (fromSec * SR), b = juce::jmin ((int) (toSec * SR), (int) x.size());
        double acc = 0.0; int cnt = 0;
        for (int i = a; i < b; ++i) { acc += (double) x[(size_t) i][0] * x[(size_t) i][0]; ++cnt; }
        return cnt ? juce::Decibels::gainToDecibels (std::sqrt (acc / cnt), -120.0) : -120.0;
    }

    juce::String f1 (double v) { return juce::String (v, 1); }
    juce::String f2 (double v) { return juce::String (v, 2); }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    auto ampForRmsDb = [] (double db) -> float {
        return (float) (juce::Decibels::decibelsToGain (db) * std::sqrt (2.0));
    };

    // 1. Bypass bit-exact ----------------------------------------------------
    {
        auto p = makeProc();
        p->bypassParam->store (1.0f);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        juce::Random rng (7);
        bool exact = true;
        for (int blk = 0; blk < 20 && exact; ++blk)
        {
            std::vector<float> in0 (512), in1 (512);
            for (int i = 0; i < 512; ++i)
            {
                in0[(size_t) i] = rng.nextFloat() * 2.0f - 1.0f;
                in1[(size_t) i] = rng.nextFloat() * 2.0f - 1.0f;
                buf.setSample (0, i, in0[(size_t) i]);
                buf.setSample (1, i, in1[(size_t) i]);
            }
            p->processBlock (buf, midi);
            for (int i = 0; i < 512; ++i)
                if (buf.getSample (0, i) != in0[(size_t) i] || buf.getSample (1, i) != in1[(size_t) i])
                    exact = false;
        }
        check (exact, "1. Bypass bit-exact (20 blocks random stereo, sample-identical)");
    }

    // 2. Loud pulled down toward target --------------------------------------
    {
        // At the DEFAULT +/-6 dB window the -6 dB vocal can only reach -12;
        // widen RANGE/MIN/MAX to +/-12 and it must land on TARGET itself.
        auto pd = makeProc();
        auto outD = renderSine (*pd, 4.0, ampForRmsDb (-6.0));
        double outDbD = rmsDbOf (outD, 3.0, 4.0);
        check (std::abs (outDbD - (-12.0)) < 1.5 && pd->getCurrentRideDb() < -5.0f,
               "2a. Loud vocal pulled down, default window caps it at -12 dB",
               "in -6.0 dBFS RMS, out " + f1 (outDbD) + ", ride "
                   + f1 (pd->getCurrentRideDb()) + " dB");

        auto p = makeProc();
        p->rangeParam->store (12.0f);
        p->rangeMinParam->store (-12.0f);
        p->rangeMaxParam->store (12.0f);
        auto out = renderSine (*p, 4.0, ampForRmsDb (-6.0));
        double outDb = rmsDbOf (out, 3.0, 4.0);
        check (std::abs (outDb - (-18.0)) < 2.0 && p->getCurrentRideDb() < -9.0f,
               "2b. Loud vocal pulled down to TARGET -18 dB (window widened to +/-12)",
               "in -6.0 dBFS RMS, out " + f1 (outDb) + ", ride "
                   + f1 (p->getCurrentRideDb()) + " dB");
    }

    // 3. Quiet lifted, capped by MAX +6 ---------------------------------------
    {
        auto p = makeProc();
        auto out = renderSine (*p, 4.0, ampForRmsDb (-30.0));
        double outDb = rmsDbOf (out, 3.0, 4.0);
        check (outDb > -26.5 && outDb < -21.5 && p->getCurrentRideDb() > 5.0f,
               "3. Quiet vocal lifted toward TARGET, capped by MAX +6 dB (lands ~-24)",
               "in -30.0 dBFS RMS, out " + f1 (outDb) + ", ride +"
                   + f1 (p->getCurrentRideDb()) + " dB");
    }

    // 4. RANGE hard limit -------------------------------------------------------
    {
        auto p = makeProc();
        p->rangeParam->store (2.0f);
        p->rangeMinParam->store (-12.0f); // widen MIN/MAX so RANGE is the binding limit
        p->rangeMaxParam->store (12.0f);
        auto out = renderSine (*p, 4.0, ampForRmsDb (-6.0));
        double outDb = rmsDbOf (out, 3.0, 4.0);
        float ride = p->getCurrentRideDb();
        check (ride >= -2.05f && ride <= 2.05f && outDb < -7.0 && outDb > -9.5,
               "4. RANGE +/-2 dB hard-limits the ride on a loud vocal",
               "ride " + f1 (ride) + " dB, out " + f1 (outDb) + " dBFS RMS");
    }

    // 5. MIN/MAX: MAX +2 caps the lift ------------------------------------------
    {
        auto p = makeProc();
        p->rangeMaxParam->store (2.0f);
        auto out = renderSine (*p, 4.0, ampForRmsDb (-30.0));
        double outDb = rmsDbOf (out, 3.0, 4.0);
        float ride = p->getCurrentRideDb();
        check (ride <= 2.05f && ride > 1.5f && outDb < -26.5 && outDb > -29.5,
               "5. MAX +2 dB caps the lift of a quiet vocal",
               "ride +" + f1 (ride) + " dB, out " + f1 (outDb) + " dBFS RMS");
    }

    // 6. RIDE SPEED step response ------------------------------------------------
    {
        double t63[3];
        for (int s = 0; s < 3; ++s)
        {
            auto p = makeProc();
            p->speedParam->store ((float) s);
            // Settle on the loud tone, then step to quiet and time the ride.
            renderSine (*p, 3.0, ampForRmsDb (-6.0));
            const float startRide = p->getCurrentRideDb();
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            double phase = 0.0, elapsed = -1.0;
            const float targetRide = 6.0f; // quiet tone wants the full +6 lift
            const float thresh = startRide + 0.632f * (targetRide - startRide);
            for (int blk = 0; blk < 600 && elapsed < 0.0; ++blk)
            {
                for (int i = 0; i < 512; ++i)
                {
                    phase += 2.0 * juce::MathConstants<double>::pi * 1000.0 / SR;
                    float smp = (float) (std::sin (phase) * ampForRmsDb (-30.0));
                    buf.setSample (0, i, smp); buf.setSample (1, i, smp);
                }
                p->processBlock (buf, midi);
                if (p->getCurrentRideDb() >= thresh)
                    elapsed = (blk + 1) * 512.0 / SR;
            }
            t63[s] = elapsed;
        }
        check (t63[2] > 0.0 && t63[2] < t63[1] * 0.6 && t63[1] < t63[0] * 0.6 && t63[0] > 0.4,
               "6. RIDE SPEED step response: Fast << Medium << Slow (t63, seconds)",
               "Slow " + f2 (t63[0]) + " s, Medium " + f2 (t63[1]) + " s, Fast " + f2 (t63[2]) + " s");
    }

    // 7. Smoothness / no zipper ----------------------------------------------------
    {
        auto p = makeProc();
        p->speedParam->store (2.0f); // Fast = worst case for zipper
        auto out = renderSine (*p, 4.0, ampForRmsDb (-6.0));
        // Implied per-sample gain from successive output/input ratios on the
        // settled segment: track max relative step between neighbours
        // where the input is away from zero crossings.
        double maxStep = 0.0;
        const double w = 2.0 * juce::MathConstants<double>::pi * 1000.0 / SR;
        double prevGain = -1.0;
        // Measure across the settle-in ramp (0.02-1.0 s), where the gain is
        // actually moving at its fastest — the strictest zipper test.
        for (int i = (int) (0.02 * SR); i < (int) (1.0 * SR); ++i)
        {
            // renderSine advances the phase BEFORE each sample, so sample
            // i (0-based, global) is sin(w * (i + 1)) * amp.
            double inS = std::sin (w * (i + 1)) * ampForRmsDb (-6.0);
            if (std::abs (inS) < 0.1) { prevGain = -1.0; continue; }
            double g = out[(size_t) i][0] / inS;
            if (prevGain > 0.0) maxStep = juce::jmax (maxStep, std::abs (g - prevGain) / prevGain);
            prevGain = g;
        }
        check (maxStep < 0.002, "7. Smooth ride: max per-sample relative gain step < 0.2% at Fast",
               "max step " + juce::String (maxStep * 100.0, 4) + " %/sample");
    }

    // 8. OUTPUT trim -----------------------------------------------------------------
    {
        auto p = makeProc();
        p->rideOnParam->store (0.0f);
        p->outputParam->store (6.0f);
        auto out = renderSine (*p, 1.5, ampForRmsDb (-20.0));
        double outDb = rmsDbOf (out, 0.5, 1.5);
        check (std::abs (outDb - (-14.0)) < 0.3,
               "8. OUTPUT trim +6 dB applies after the ride (RIDE OFF)",
               "in -20.0, out " + f1 (outDb) + " dBFS RMS");
    }

    // 9. RIDE OFF unity ----------------------------------------------------------------
    {
        auto p = makeProc();
        p->rideOnParam->store (0.0f);
        auto out = renderSine (*p, 1.5, ampForRmsDb (-20.0));
        double outDb = rmsDbOf (out, 0.5, 1.5);
        check (std::abs (outDb - (-20.0)) < 0.15,
               "9. RIDE OFF + OUTPUT 0 = unity pass",
               "in -20.0, out " + f1 (outDb) + " dBFS RMS");
    }

    // 10. Latency -----------------------------------------------------------------------
    {
        auto p = makeProc();
        check (p->getLatencySamples() == 0, "10. Latency 0 samples (no lookahead)",
               "getLatencySamples() = " + juce::String (p->getLatencySamples()));
    }

    // 11. Stability soak ------------------------------------------------------------------
    {
        bool ok = true;
        auto p = makeProc();
        p->speedParam->store (2.0f);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        juce::Random rng (3);
        for (int blk = 0; blk < 500 && ok; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                float s = blk < 250 ? 0.0f : (rng.nextFloat() * 2.0f - 1.0f);
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            p->processBlock (buf, midi);
            for (int i = 0; i < 512; ++i)
                if (! std::isfinite (buf.getSample (0, i)) || std::abs (buf.getSample (0, i)) > 4.0f)
                    ok = false;
        }
        check (ok, "11. Stability soak: silence then full-scale noise, finite & bounded");
    }

    // 12. Gap freeze trajectory (Duke requirement 6) -------------------------
    // After a phrase ends, the ride must HOLD at its phrase-end value
    // through the gap — not chase the decaying detector upward toward the
    // +6 cap. Probe: settle on a -12 dBFS RMS phrase (ride settles at the
    // -6 default cap, Duke's exact scenario), then 3 s of silence,
    // tracking the ride after every block.
    {
        auto ampForDb = ampForRmsDb (-12.0);
        for (int s = 1; s <= 2; ++s) // Medium, Fast
        {
            auto p = makeProc();
            p->speedParam->store ((float) s);
            renderSine (*p, 2.5, ampForDb);
            const float settled = p->getCurrentRideDb();
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            buf.clear();
            float maxGap = settled;
            const int blocks = (int) (3.0 * SR / 512);
            for (int b = 0; b < blocks; ++b)
            {
                buf.clear();
                p->processBlock (buf, midi);
                maxGap = juce::jmax (maxGap, p->getCurrentRideDb());
            }
            const float finalRide = p->getCurrentRideDb();
            const float excursion = maxGap - settled;
            check (excursion < 0.75f && std::abs (finalRide - settled) < 0.75f,
                   juce::String (s == 1 ? "12a. Gap freeze (Medium): ride holds phrase-end value through 3 s silence"
                                        : "12b. Gap freeze (Fast): ride holds phrase-end value through 3 s silence"),
                   "settled " + f1 (settled) + " dB, max in gap " + f1 (maxGap)
                       + " dB (excursion +" + f1 (excursion) + " dB), final " + f1 (finalRide) + " dB");
        }
        // Silence from a cold start is never lifted.
        auto p = makeProc();
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        buf.clear();
        for (int b = 0; b < (int) (1.5 * SR / 512); ++b)
        {
            buf.clear();
            p->processBlock (buf, midi);
        }
        check (std::abs (p->getCurrentRideDb()) < 0.05f,
               "12c. Silence from cold start is never lifted",
               "ride after 1.5 s silence " + f1 (p->getCurrentRideDb()) + " dB");
    }

    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PASS" : "FAILURES PRESENT", failures);
    return failures == 0 ? 0 : 1;
}
