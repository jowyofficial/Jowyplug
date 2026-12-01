#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

// Everything the analyser learned about a sound, already expressed in synth terms.
struct AnalysisResult
{
    bool ok = false;
    juce::String message;            // error text when !ok

    // Pitch
    bool pitched = false;
    float fundamentalHz = 0.0f;
    float pitchConfidence = 0.0f;
    int rootNote = -1;               // nearest MIDI note
    float centsOffset = 0.0f;        // fundamental vs rootNote, in cents

    // Timbre
    std::vector<float> harmonics;    // relative amplitudes of harmonics 1..N (max 1)
    float noiseLevel = 0.0f;         // synth noise level 0..1
    float harmonicRatio = 1.0f;      // fraction of energy in harmonic peaks

    // Amplitude envelope (seconds / level)
    float attack = 0.005f, decay = 0.3f, sustain = 1.0f, release = 0.3f;
    bool sustained = true;

    // Filter (brightness over time)
    int filterType = 0;
    float cutoff = 20000.0f;         // at MIDI note 60 when keytrack is on
    float resonance = 0.05f;
    float filterEnvAmt = 0.0f;
    float filterDecay = 0.4f;
    float keytrack = 0.0f;
    float brightnessEarlyHz = 0.0f, brightnessLateHz = 0.0f;

    // Modulation & space
    float vibratoRateHz = 5.0f;
    float vibratoDepthSemis = 0.0f;
    float stereoWidth = 0.0f;        // side / mid ratio
    float chorusMix = 0.0f;

    juce::String summary;            // human-readable report
};

class SoundAnalyzer
{
public:
    // Analyse a clip (ideally one isolated note). Runs on a background thread.
    static AnalysisResult analyse (const juce::AudioBuffer<float>& audio, double sampleRate);

    // Single-frame YIN pitch estimate. Returns 0 if no pitch was found.
    static float detectPitch (const float* samples, int numSamples, double sampleRate,
                              float minHz, float maxHz, float& confidence);

    static juce::String noteName (int midiNote);
};
