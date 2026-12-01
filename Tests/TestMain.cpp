// Command-line tests for SoundMatch Synth.
//   SoundMatchTests [output-folder-for-example-clips]
// Exercises the analyser on synthetic sounds with known properties, renders
// every factory preset, checks state save/load, and round-trips a match:
// analyse a clip -> set up the synth -> render -> analyse the synth's output.

#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

namespace
{
    int failures = 0;

    void check (bool condition, const juce::String& what)
    {
        std::cout << (condition ? "  [ok]   " : "  [FAIL] ") << what << std::endl;
        if (! condition)
            ++failures;
    }

    constexpr double sr = 48000.0;

    // Sustained tone: given harmonics, ADSR, optional vibrato and noise, stereo.
    juce::AudioBuffer<float> makeTone (float f0, const std::vector<float>& harmonics, float attack, float decay,
                                       float sustain, float hold, float release, float vibRate = 0.0f,
                                       float vibCents = 0.0f, float noise = 0.0f, float width = 0.0f)
    {
        const int len = (int) ((attack + decay + hold + release + 0.2) * sr);
        juce::AudioBuffer<float> b (2, len);
        juce::Random rng (42);
        double phase = 0.0;

        for (int i = 0; i < len; ++i)
        {
            const double t = i / sr;
            float env;
            if (t < attack)                         env = (float) (t / attack);
            else if (t < attack + decay)            env = 1.0f - (1.0f - sustain) * (float) ((t - attack) / decay);
            else if (t < attack + decay + hold)     env = sustain;
            else if (t < attack + decay + hold + release)
                env = sustain * (float) (1.0 - (t - attack - decay - hold) / release);
            else                                    env = 0.0f;

            const double f = f0 * std::pow (2.0, vibCents / 1200.0 * std::sin (2.0 * juce::MathConstants<double>::pi * vibRate * t));
            phase += f / sr;

            float s = 0.0f;
            for (size_t k = 0; k < harmonics.size(); ++k)
                s += harmonics[k] * (float) std::sin (2.0 * juce::MathConstants<double>::pi * phase * (double) (k + 1));
            s += noise * (rng.nextFloat() * 2.0f - 1.0f);
            s *= 0.3f * env;

            const float side = width * (float) std::sin (2.0 * juce::MathConstants<double>::pi * phase * 1.003);
            b.setSample (0, i, s + side * 0.3f * env);
            b.setSample (1, i, s - side * 0.3f * env);
        }
        return b;
    }

    // Pluck: saw-like tone with exponential decay and a darkening spectrum.
    juce::AudioBuffer<float> makePluck (float f0, float decaySec)
    {
        const int len = (int) ((decaySec * 1.2 + 0.1) * sr);
        juce::AudioBuffer<float> b (1, len);
        for (int i = 0; i < len; ++i)
        {
            const double t = i / sr;
            float s = 0.0f;
            for (int k = 1; k <= 40; ++k)
            {
                // Higher harmonics die faster -> brightness falls over time
                const double hk = std::exp (-t * (4.6 / decaySec) * (1.0 + 0.25 * (k - 1)));
                s += (float) (hk / k * std::sin (2.0 * juce::MathConstants<double>::pi * f0 * k * t));
            }
            const float attack = (float) juce::jmin (1.0, t / 0.002);
            b.setSample (0, i, 0.4f * s * attack);
        }
        return b;
    }

    bool writeAiff (const juce::AudioBuffer<float>& buffer, const juce::File& file)
    {
        file.deleteFile();
        juce::AiffAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream (file.createOutputStream().release());
        if (stream == nullptr)
            return false;
        std::unique_ptr<juce::AudioFormatWriter> writer (
            format.createWriterFor (stream.get(), sr, (unsigned int) buffer.getNumChannels(), 24, {}, 0));
        if (writer == nullptr)
            return false;
        stream.release(); // owned by the writer now
        return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    }

    juce::AudioBuffer<float> renderNote (SoundMatchAudioProcessor& proc, int note, double holdSec, double tailSec)
    {
        const int block = 512;
        const int total = (int) ((holdSec + tailSec) * sr);
        juce::AudioBuffer<float> out (2, total);
        out.clear();
        juce::AudioBuffer<float> buf (2, block);

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            buf.setSize (2, n, false, false, true);
            juce::MidiBuffer midi;
            if (pos == 0) midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 127), 0);
            const int offAt = (int) (holdSec * sr);
            if (offAt >= pos && offAt < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, note), offAt - pos);
            proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, buf, ch, 0, n);
        }
        return out;
    }

    float cosineSimilarity (const std::vector<float>& a, const std::vector<float>& b, size_t n)
    {
        double ab = 0, aa = 0, bb = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double x = i < a.size() ? a[i] : 0.0, y = i < b.size() ? b[i] : 0.0;
            ab += x * y; aa += x * x; bb += y * y;
        }
        return (aa > 0 && bb > 0) ? (float) (ab / std::sqrt (aa * bb)) : 0.0f;
    }

    float param (SoundMatchAudioProcessor& p, const juce::String& id)
    {
        return p.apvts.getRawParameterValue (id)->load();
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const juce::File exampleDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                           : juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SoundMatchExamples");
    exampleDir.createDirectory();

    //--------------------------------------------------------------------------
    std::cout << "\n1) Sustained tone with vibrato (220 Hz = A2 in Logic)" << std::endl;
    const std::vector<float> leadHarm { 1.0f, 0.6f, 0.4f, 0.25f, 0.15f, 0.1f, 0.05f, 0.03f };
    const auto lead = makeTone (220.0f, leadHarm, 0.08f, 0.2f, 0.6f, 1.5f, 0.3f, 5.5f, 30.0f, 0.0f, 0.15f);
    {
        const auto r = SoundAnalyzer::analyse (lead, sr);
        std::cout << r.summary << std::endl;
        check (r.ok && r.pitched, "pitched");
        check (std::abs (r.fundamentalHz - 220.0f) < 3.0f, "f0 ~ 220 Hz (got " + juce::String (r.fundamentalHz, 2) + ")");
        check (r.rootNote == 57, "root note A2 (Logic) = MIDI 57");
        check (r.sustained, "detected as sustained");
        check (std::abs (r.sustain - 0.6f) < 0.15f, "sustain ~ 0.6 (got " + juce::String (r.sustain, 2) + ")");
        check (r.attack > 0.04f && r.attack < 0.2f, "attack ~ 80 ms (got " + juce::String (r.attack, 3) + ")");
        check (cosineSimilarity (r.harmonics, leadHarm, 16) > 0.97f, "harmonic shape matches");
        check (r.vibratoDepthSemis > 0.15f && std::abs (r.vibratoRateHz - 5.5f) < 1.2f,
               "vibrato ~5.5 Hz (got " + juce::String (r.vibratoRateHz, 2) + " Hz, " + juce::String (r.vibratoDepthSemis, 2) + " st)");
        check (r.chorusMix > 0.0f, "stereo width -> chorus");
        writeAiff (lead, exampleDir.getChildFile ("Example - Vibrato Lead A2.aif"));
    }

    //--------------------------------------------------------------------------
    std::cout << "\n2) Decaying pluck (110 Hz, darkens over time)" << std::endl;
    const auto pluck = makePluck (110.0f, 1.2f);
    {
        const auto r = SoundAnalyzer::analyse (pluck, sr);
        std::cout << r.summary << std::endl;
        check (r.ok && r.pitched && std::abs (r.fundamentalHz - 110.0f) < 2.0f, "f0 ~ 110 Hz (got " + juce::String (r.fundamentalHz, 2) + ")");
        check (! r.sustained && r.sustain == 0.0f, "detected as decaying (sustain 0)");
        check (r.decay > 0.4f && r.decay < 2.5f, "decay ~ 1.2 s (got " + juce::String (r.decay, 2) + ")");
        check (r.filterEnvAmt > 0.0f, "brightness drop -> filter envelope (" + juce::String (r.filterEnvAmt, 2) + ")");
        writeAiff (pluck, exampleDir.getChildFile ("Example - Pluck A1.aif"));
    }

    //--------------------------------------------------------------------------
    std::cout << "\n3) Noise burst (unpitched)" << std::endl;
    {
        juce::AudioBuffer<float> hat (1, (int) (0.3 * sr));
        juce::Random rng (7);
        for (int i = 0; i < hat.getNumSamples(); ++i)
            hat.setSample (0, i, 0.5f * (rng.nextFloat() * 2.0f - 1.0f) * (float) std::exp (-i / (0.05 * sr)));
        const auto r = SoundAnalyzer::analyse (hat, sr);
        std::cout << r.summary << std::endl;
        check (r.ok && ! r.pitched, "detected as unpitched");
        check (r.noiseLevel > 0.5f, "uses noise");
        writeAiff (hat, exampleDir.getChildFile ("Example - Noise Hit.aif"));
    }

    //--------------------------------------------------------------------------
    std::cout << "\n4) Organ-like tone, written as AIFF example" << std::endl;
    {
        const auto organ = makeTone (261.63f, { 1.0f, 0.8f, 0.6f, 0.5f, 0.0f, 0.3f, 0.0f, 0.3f }, 0.01f, 0.01f, 1.0f, 1.5f, 0.05f);
        writeAiff (organ, exampleDir.getChildFile ("Example - Organ C3.aif"));
        const auto r = SoundAnalyzer::analyse (organ, sr);
        std::cout << r.summary << std::endl;
        check (r.rootNote == 60, "root note C3 (MIDI 60)");
    }

    //--------------------------------------------------------------------------
    std::cout << "\n5) Processor: every factory preset renders cleanly" << std::endl;
    {
        SoundMatchAudioProcessor proc;
        proc.setPlayConfigDetails (0, 2, sr, 512);
        proc.prepareToPlay (sr, 512);

        bool allFinite = true, allAudible = true, noneClipping = true;
        for (int i = 0; i < proc.getPresetManager().getNumFactoryPresets(); ++i)
        {
            proc.getPresetManager().loadPreset (i);
            const auto out = renderNote (proc, 48, 0.6, 0.4);
            float peak = 0.0f;
            bool finite = true;
            for (int ch = 0; ch < 2; ++ch)
                for (int s = 0; s < out.getNumSamples(); ++s)
                {
                    const float v = out.getSample (ch, s);
                    finite = finite && std::isfinite (v);
                    peak = juce::jmax (peak, std::abs (v));
                }
            std::cout << "    " << proc.getPresetManager().getPresetCategory (i) << " / "
                      << proc.getPresetManager().getPresetName (i) << ": peak " << juce::String (peak, 3) << std::endl;
            allFinite = allFinite && finite;
            allAudible = allAudible && peak > 0.005f;
            noneClipping = noneClipping && peak < 1.5f;

            // Let effects tails die between presets
            renderNote (proc, 0, 0.0, 0.0);
        }
        check (allFinite, "no NaN/Inf in any preset");
        check (allAudible, "every preset makes sound");
        check (noneClipping, "no preset is far above 0 dBFS");
    }

    //--------------------------------------------------------------------------
    std::cout << "\n6) Match round trip: analyse -> configure synth -> render -> analyse again" << std::endl;
    {
        SoundMatchAudioProcessor proc;
        proc.setPlayConfigDetails (0, 2, sr, 512);
        proc.prepareToPlay (sr, 512);

        juce::String error;
        const auto file = exampleDir.getChildFile ("Example - Vibrato Lead A2.aif");
        check (proc.loadReferenceFile (file, error), "load AIFF reference " + error);

        const auto original = proc.analyseRegionNow();
        proc.applyAnalysisResult (original);
        check ((int) param (proc, IDs::osc1Wave) == waveMatched, "osc 1 switched to Matched wave");
        check (proc.getMatchedRootNote() == 57, "root note stored");

        const auto rendered = renderNote (proc, original.rootNote, 1.8, 0.6);
        const auto again = SoundAnalyzer::analyse (rendered, sr);
        std::cout << "  synth result:\n" << again.summary << std::endl;

        check (std::abs (again.fundamentalHz - original.fundamentalHz) < 3.0f,
               "synth plays the same pitch (" + juce::String (again.fundamentalHz, 1) + " Hz)");
        check (cosineSimilarity (again.harmonics, original.harmonics, 16) > 0.95f,
               "synth timbre matches (cos sim " + juce::String (cosineSimilarity (again.harmonics, original.harmonics, 16), 3) + ")");
        check (std::abs (again.sustain - original.sustain) < 0.2f, "synth sustain level matches");

        // Pluck round trip
        const auto pluckFile = exampleDir.getChildFile ("Example - Pluck A1.aif");
        proc.loadReferenceFile (pluckFile, error);
        const auto p0 = proc.analyseRegionNow();
        proc.applyAnalysisResult (p0);
        const auto p1 = SoundAnalyzer::analyse (renderNote (proc, p0.rootNote, 1.5, 0.3), sr);
        std::cout << "  pluck synth result:\n" << p1.summary << std::endl;
        check (! p1.sustained, "synth pluck decays");
        check (std::abs (p1.decay - p0.decay) / p0.decay < 0.5f,
               "synth pluck decay similar (" + juce::String (p1.decay, 2) + " vs " + juce::String (p0.decay, 2) + " s)");

        // Region selection
        proc.setAnalysisRegion (0.1, 0.5);
        const auto [s, e] = proc.getAnalysisRegion();
        check (std::abs (s - 0.1) < 1e-6 && std::abs (e - 0.5) < 1e-6, "analysis region stored");

        // Reference playback
        proc.setReferencePlaying (true);
        renderNote (proc, 0, 0.1, 0.0);
        check (proc.getReferencePlayheadSeconds() > 0.1, "reference playback advances");
        proc.setReferencePlaying (false);
    }

    //--------------------------------------------------------------------------
    std::cout << "\n7) State save / restore (incl. matched wave)" << std::endl;
    {
        SoundMatchAudioProcessor a, b;
        a.setMatchedHarmonics ({ 1.0f, 0.0f, 0.5f, 0.25f });
        a.apvts.getParameter (IDs::cutoff)->setValueNotifyingHost (0.3f);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto h = b.getMatchedHarmonics();
        check (h.size() == 4 && std::abs (h[2] - 0.5f) < 1e-4f, "matched harmonics restored");
        check (std::abs (b.apvts.getParameter (IDs::cutoff)->getValue() - 0.3f) < 1e-4f, "parameters restored");
    }

    //--------------------------------------------------------------------------
    std::cout << "\n8) User presets save / load / delete" << std::endl;
    {
        SoundMatchAudioProcessor proc;
        auto& pm = proc.getPresetManager();
        const int before = pm.getNumPresets();
        proc.apvts.getParameter (IDs::resonance)->setValueNotifyingHost (0.77f);
        check (pm.saveUserPreset ("__test preset__"), "save user preset");
        check (pm.getNumPresets() == before + 1, "user preset listed");
        const int idx = pm.getCurrentIndex();
        pm.loadPreset (0);
        pm.loadPreset (idx);
        check (std::abs (proc.apvts.getParameter (IDs::resonance)->getValue() - 0.77f) < 1e-3f, "user preset loads");
        check (pm.deleteUserPreset (idx) && pm.getNumPresets() == before, "user preset deleted");
    }

    //--------------------------------------------------------------------------
    // Optional: SoundMatchTests <examples-dir> <screenshot.png>
    if (argc > 2)
    {
        SoundMatchAudioProcessor proc;
        proc.setPlayConfigDetails (0, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        juce::String error;
        proc.loadReferenceFile (exampleDir.getChildFile ("Example - Vibrato Lead A2.aif"), error);
        proc.setAnalysisRegion (0.0, 1.6);
        proc.applyAnalysisResult (proc.analyseRegionNow());

        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        editor->setVisible (true);
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        std::cout << "Screenshot written to " << out.getFullPathName() << std::endl;
    }

    std::cout << "\nExample clips written to: " << exampleDir.getFullPathName() << std::endl;
    std::cout << (failures == 0 ? "\nALL TESTS PASSED" : "\nFAILURES: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
