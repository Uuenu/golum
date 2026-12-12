// Offline renderer: plays a phrase through every factory preset, writes WAVs,
// reports level / NaN statistics, and snapshots the editor to a PNG.
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    constexpr double sr = 48000.0;
    constexpr int block = 256;
    const int totalSamples = (int) (sr * 6.0);
    int failures = 0;

    GolumProcessor proc;
    proc.setPlayConfigDetails (0, 2, sr, block);
    proc.prepareToPlay (sr, block);

    for (int prog = 0; prog < proc.getNumPrograms(); ++prog)
    {
        proc.setCurrentProgram (prog);
        proc.getEngine().reset();

        juce::AudioBuffer<float> out (2, totalSamples), buf (2, block);
        // phrase: a chord, then a melody line
        struct Ev { double t; int note; bool on; };
        std::vector<Ev> evs { { 0.0, 48, true }, { 0.0, 55, true }, { 0.0, 63, true }, { 1.6, 48, false }, { 1.6, 55, false }, { 1.6, 63, false } };
        const int line[] = { 60, 67, 70, 72, 75, 72, 67, 79 };
        for (int i = 0; i < 8; ++i) { evs.push_back ({ 2.0 + i * 0.3, line[i], true }); evs.push_back ({ 2.0 + i * 0.3 + 0.22, line[i], false }); }

        double peak = 0, sumSq = 0; bool bad = false;
        for (int pos = 0; pos < totalSamples; pos += block)
        {
            const int n = std::min (block, totalSamples - pos);
            juce::MidiBuffer midi;
            for (auto& e : evs)
            {
                const int s = (int) (e.t * sr);
                if (s >= pos && s < pos + n)
                    midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, e.note), s - pos);
            }
            buf.setSize (2, n, false, false, true);
            proc.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
            {
                out.copyFrom (c, pos, buf, c, 0, n);
                for (int i = 0; i < n; ++i)
                {
                    const float x = buf.getSample (c, i);
                    if (! std::isfinite (x)) bad = true;
                    peak = std::max (peak, (double) std::abs (x));
                    sumSq += (double) x * x;
                }
            }
        }
        const double rms = std::sqrt (sumSq / (2.0 * totalSamples));
        const auto name = proc.getProgramName (prog);
        std::printf ("%-14s peak %.3f  rms %.4f  %s\n", name.toRawUTF8(), peak, rms, bad ? "NaN/INF!" : "ok");
        if (bad || peak < 0.01) ++failures;

        auto file = outDir.getChildFile (juce::String (prog + 1).paddedLeft ('0', 2) + "_" + name.replace (" ", "_") + ".wav");
        file.deleteFile();
        juce::WavAudioFormat wav;
        if (auto stream = file.createOutputStream())
            if (auto writer = wav.createWriterFor (stream.release(), sr, 2, 24, {}, 0))
                std::unique_ptr<juce::AudioFormatWriter> (writer)->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }

    // UI snapshot, with a couple of notes held so the scope shows something.
    proc.setCurrentProgram (3);
    {
        juce::MidiBuffer midi; midi.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0);
        juce::AudioBuffer<float> b (2, block);
        for (int i = 0; i < 400; ++i) { proc.processBlock (b, midi); midi.clear(); }
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditorAndMakeActive());
    editor->setSize (editor->getWidth(), editor->getHeight());
    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::PNGImageFormat png;
    auto pngFile = outDir.getChildFile ("ui.png");
    pngFile.deleteFile();
    if (auto stream = pngFile.createOutputStream())
        png.writeImageToStream (image, *stream);
    editor.reset();

    std::printf ("wrote %s\n", outDir.getFullPathName().toRawUTF8());
    return failures == 0 ? 0 : 1;
}
