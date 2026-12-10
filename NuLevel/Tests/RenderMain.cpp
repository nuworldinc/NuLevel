//==============================================================================
/** Offline renderer: raw vs ridden A/B of an input WAV through NuLevel at
    DEFAULT settings. Prints the RMS of the raw and ridden files plus the
    short-window (0.5 s) RMS spread of each — the ridden file's spread
    must be smaller (that is the rider doing its job on a level-varying
    vocal).
    Usage: NuLevelRender <in.wav> <outPrefix>
    Writes <outPrefix>--raw.wav and <outPrefix>--ridden.wav */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include <cstdio>
#include <cmath>

static juce::AudioBuffer<float> renderThrough (NuLevelProcessor& proc, const juce::AudioBuffer<float>& in)
{
    juce::AudioBuffer<float> work (2, in.getNumSamples());
    work.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
    if (in.getNumChannels() > 1) work.copyFrom (1, 0, in, 1, 0, in.getNumSamples());
    else work.copyFrom (1, 0, in, 0, 0, in.getNumSamples());

    juce::MidiBuffer midi;
    int total = work.getNumSamples();
    for (int pos = 0; pos < total; pos += 512)
    {
        int n = juce::jmin (512, total - pos);
        juce::AudioBuffer<float> sub (work.getArrayOfWritePointers(), 2, pos, n);
        proc.processBlock (sub, midi);
    }
    return work;
}

static double rmsDb (const juce::AudioBuffer<float>& b)
{
    double acc = 0.0; int cnt = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto* d = b.getReadPointer (ch);
        for (int i = 0; i < b.getNumSamples(); ++i) { acc += (double) d[i] * d[i]; ++cnt; }
    }
    return cnt ? juce::Decibels::gainToDecibels (std::sqrt (acc / cnt), -120.0) : -120.0;
}

// Std-dev of 0.5 s window RMS values (dB) — the level "wander" of the file.
static double windowSpreadDb (const juce::AudioBuffer<float>& b, double sr)
{
    const int win = (int) (0.5 * sr);
    std::vector<double> vals;
    for (int pos = 0; pos + win <= b.getNumSamples(); pos += win)
    {
        double acc = 0.0;
        auto* d = b.getReadPointer (0);
        for (int i = 0; i < win; ++i) acc += (double) d[pos + i] * d[pos + i];
        double r = std::sqrt (acc / win);
        if (r > 1.0e-4) vals.push_back (juce::Decibels::gainToDecibels (r, -120.0));
    }
    if (vals.size() < 3) return 0.0;
    double mean = 0.0; for (auto v : vals) mean += v; mean /= (double) vals.size();
    double var = 0.0; for (auto v : vals) var += (v - mean) * (v - mean);
    return std::sqrt (var / (double) vals.size());
}

static bool writeWav (const juce::AudioBuffer<float>& buf, double sr, const juce::File& outFile)
{
    outFile.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (new juce::FileOutputStream (outFile), sr, 2, 24, {}, 0));
    if (writer == nullptr) return false;
    return writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: NuLevelRender <in.wav> <outPrefix>\n"); return 2; }
    juce::File inFile (juce::String (argv[1]).unquoted());
    juce::String prefix (argv[2]);

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (inFile));
    if (reader == nullptr) { std::printf ("cannot read %s\n", inFile.getFullPathName().toRawUTF8()); return 2; }
    juce::AudioBuffer<float> in ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&in, 0, (int) reader->lengthInSamples, 0, true, true);
    const double sr = reader->sampleRate;
    std::printf ("input RMS %.2f dBFS, window spread %.2f dB (%d ch, %.0f Hz, %.2f s)\n",
                 rmsDb (in), windowSpreadDb (in, sr), in.getNumChannels(), sr,
                 in.getNumSamples() / sr);

    {
        juce::AudioBuffer<float> raw (2, in.getNumSamples());
        raw.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
        if (in.getNumChannels() > 1) raw.copyFrom (1, 0, in, 1, 0, in.getNumSamples());
        else raw.copyFrom (1, 0, in, 0, 0, in.getNumSamples());
        juce::File out (prefix + "--raw.wav");
        bool ok = writeWav (raw, sr, out);
        std::printf ("raw -> %s\n", ok ? out.getFullPathName().toRawUTF8() : "FAILED");
        if (! ok) return 1;
    }

    {
        NuLevelProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        auto outBuf = renderThrough (proc, in);
        juce::File out (prefix + "--ridden.wav");
        bool ok = writeWav (outBuf, sr, out);
        std::printf ("ridden (defaults: TARGET -18, RANGE +/-6, Medium): RMS %.2f dBFS, window spread %.2f dB -> %s\n",
                     rmsDb (outBuf), windowSpreadDb (outBuf, sr),
                     ok ? out.getFullPathName().toRawUTF8() : "FAILED");
        if (! ok) return 1;
    }
    return 0;
}
