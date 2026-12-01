#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP.h"
#include "Parameters.h"
#include "Wavetable.h"

// Raw parameter pointers, read once per block by every voice.
struct SynthParams
{
    explicit SynthParams (juce::AudioProcessorValueTreeState& s);

    struct Osc
    {
        std::atomic<float>* wave;
        std::atomic<float>* octave;
        std::atomic<float>* semi;
        std::atomic<float>* fine;
        std::atomic<float>* level;
        std::atomic<float>* unison;
        std::atomic<float>* detune;
    };

    Osc osc1, osc2;
    std::atomic<float>* subLevel;
    std::atomic<float>* noiseLevel;
    std::atomic<float>* filterType;
    std::atomic<float>* cutoff;
    std::atomic<float>* resonance;
    std::atomic<float>* filterEnvAmt;
    std::atomic<float>* keytrack;
    std::atomic<float>* drive;
    std::atomic<float>* fAttack;
    std::atomic<float>* fDecay;
    std::atomic<float>* fSustain;
    std::atomic<float>* fRelease;
    std::atomic<float>* attack;
    std::atomic<float>* decay;
    std::atomic<float>* sustain;
    std::atomic<float>* release;
    std::atomic<float>* lfoShape;
    std::atomic<float>* lfoRate;
    std::atomic<float>* lfoPitch;
    std::atomic<float>* lfoFilter;
    std::atomic<float>* lfoAmp;
    std::atomic<float>* velocity;
};

class SynthSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

class SynthVoice : public juce::SynthesiserVoice
{
public:
    SynthVoice (const SynthParams& params, const WaveBank& bank);

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<SynthSound*> (s) != nullptr; }

    void startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int currentPitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int controllerNumber, int newValue) override;
    void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override;
    using juce::SynthesiserVoice::renderNextBlock;

private:
    static constexpr int maxUnison = 7;
    static constexpr int controlRate = 16; // samples between modulation updates

    struct OscState
    {
        double phase[maxUnison] {};
    };

    void resetVoiceState();

    const SynthParams& p;
    const WaveBank& bank;

    Envelope ampEnv, filterEnv;
    StereoSVF svf1, svf2;
    LFO lfo;
    juce::Random rng;

    OscState osc1, osc2;
    double subPhase = 0.0;

    int note = 60;
    float velocityGain = 1.0f;
    float bendSemis = 0.0f;
    float modWheel = 0.0f;
};
