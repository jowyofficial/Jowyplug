#include "PresetManager.h"
#include "Parameters.h"

// Factory library. Values are in real units (Hz, seconds, 0..1, dB, choice index).
// Anything not listed uses the parameter's default value.
const std::vector<FactoryPreset>& getFactoryPresets()
{
    using namespace IDs;

    static const std::vector<FactoryPreset> presets
    {
        { "Init", "Init Saw", {}, {} },

        //======================================================================
        { "Bass", "Sub Bass",
          { { osc1Wave, waveSine }, { osc1Octave, -1 }, { osc1Level, 0.9f }, { subLevel, 0.3f },
            { cutoff, 2000.0f }, { attack, 0.003f }, { decay, 0.3f }, { sustain, 1.0f }, { release, 0.12f } } },

        { "Bass", "Acid Bass",
          { { osc1Wave, waveSaw }, { osc1Octave, -1 }, { filterType, filterLP24 }, { cutoff, 300.0f },
            { resonance, 0.75f }, { filterEnvAmt, 0.55f }, { fDecay, 0.25f }, { fSustain, 0.0f },
            { drive, 0.5f }, { attack, 0.002f }, { decay, 0.3f }, { sustain, 0.7f }, { release, 0.08f } } },

        { "Bass", "Reese Bass",
          { { osc1Wave, waveSaw }, { osc1Octave, -1 }, { osc1Unison, 4 }, { osc1Detune, 0.35f },
            { osc2Wave, waveSaw }, { osc2Octave, -1 }, { osc2Level, 0.6f }, { osc2Fine, 12.0f },
            { filterType, filterLP24 }, { cutoff, 900.0f }, { resonance, 0.2f },
            { attack, 0.005f }, { sustain, 1.0f }, { release, 0.15f } } },

        { "Bass", "Pluck Bass",
          { { osc1Wave, waveSquare }, { osc1Octave, -1 }, { cutoff, 400.0f }, { filterEnvAmt, 0.5f },
            { fDecay, 0.18f }, { fSustain, 0.0f }, { decay, 0.4f }, { sustain, 0.2f }, { release, 0.1f } } },

        { "Bass", "Fat Analog Bass",
          { { osc1Wave, waveSaw }, { osc1Octave, -1 }, { osc2Wave, waveSquare }, { osc2Octave, -1 },
            { osc2Level, 0.6f }, { osc2Fine, -8.0f }, { filterType, filterLP24 }, { cutoff, 600.0f },
            { resonance, 0.3f }, { filterEnvAmt, 0.35f }, { fDecay, 0.3f }, { fSustain, 0.2f },
            { drive, 0.3f }, { sustain, 0.9f }, { release, 0.1f } } },

        { "Bass", "808 Sub",
          { { osc1Wave, waveSine }, { osc1Octave, -1 }, { drive, 0.35f }, { cutoff, 20000.0f },
            { attack, 0.001f }, { decay, 1.5f }, { sustain, 0.0f }, { release, 0.8f } } },

        //======================================================================
        { "Lead", "Supersaw Lead",
          { { osc1Wave, waveSaw }, { osc1Unison, 7 }, { osc1Detune, 0.45f },
            { osc2Wave, waveSaw }, { osc2Unison, 5 }, { osc2Octave, 1 }, { osc2Level, 0.4f },
            { cutoff, 9000.0f }, { chorusMix, 0.3f }, { delayMix, 0.25f }, { delayTime, 0.375f },
            { reverbMix, 0.2f }, { sustain, 1.0f }, { release, 0.3f } } },

        { "Lead", "Square Lead",
          { { osc1Wave, waveSquare }, { osc2Wave, wavePulse }, { osc2Level, 0.5f }, { osc2Fine, 6.0f },
            { cutoff, 5000.0f }, { resonance, 0.2f }, { lfoRate, 5.5f }, { lfoPitch, 0.25f },
            { delayMix, 0.2f }, { sustain, 1.0f }, { release, 0.15f } } },

        { "Lead", "Screamer",
          { { osc1Wave, waveSaw }, { osc2Wave, waveSaw }, { osc2Level, 0.5f }, { osc2Semi, 7 },
            { filterType, filterLP24 }, { cutoff, 2500.0f }, { resonance, 0.6f }, { filterEnvAmt, 0.3f },
            { drive, 0.7f }, { sustain, 1.0f }, { release, 0.2f }, { delayMix, 0.15f } } },

        { "Lead", "Soft Sine Lead",
          { { osc1Wave, waveSine }, { osc2Wave, waveTriangle }, { osc2Level, 0.35f }, { osc2Octave, 1 },
            { cutoff, 6000.0f }, { attack, 0.03f }, { sustain, 1.0f }, { release, 0.35f },
            { lfoRate, 5.2f }, { lfoPitch, 0.2f }, { reverbMix, 0.3f } } },

        { "Lead", "Chiptune",
          { { osc1Wave, waveSquare }, { osc2Wave, wavePulse }, { osc2Level, 0.3f }, { osc2Octave, 1 },
            { cutoff, 20000.0f }, { resonance, 0.0f }, { attack, 0.001f }, { sustain, 1.0f }, { release, 0.05f } } },

        //======================================================================
        { "Keys", "Electric Piano",
          { { osc1Wave, waveMatched }, { osc1Level, 0.85f }, { osc2Wave, waveSine }, { osc2Level, 0.25f },
            { cutoff, 6000.0f }, { filterEnvAmt, 0.25f }, { fDecay, 0.6f }, { fSustain, 0.0f },
            { attack, 0.002f }, { decay, 1.8f }, { sustain, 0.15f }, { release, 0.4f },
            { lfoRate, 4.5f }, { lfoAmp, 0.15f }, { chorusMix, 0.35f }, { reverbMix, 0.15f } },
          { 1.0f, 0.5f, 0.15f, 0.3f, 0.05f, 0.1f, 0.02f, 0.05f } },

        { "Keys", "Drawbar Organ",
          { { osc1Wave, waveMatched }, { osc1Level, 0.8f }, { subLevel, 0.5f }, { cutoff, 20000.0f },
            { attack, 0.005f }, { decay, 0.1f }, { sustain, 1.0f }, { release, 0.05f },
            { lfoRate, 6.0f }, { lfoAmp, 0.1f }, { chorusMix, 0.4f }, { reverbMix, 0.15f } },
          { 1.0f, 0.8f, 0.6f, 0.5f, 0.0f, 0.3f, 0.0f, 0.3f } },

        { "Keys", "Bell Keys",
          { { osc1Wave, waveMatched }, { osc2Wave, waveSine }, { osc2Octave, 2 }, { osc2Level, 0.2f },
            { cutoff, 20000.0f }, { attack, 0.001f }, { decay, 2.5f }, { sustain, 0.0f }, { release, 2.5f },
            { reverbMix, 0.3f } },
          { 1.0f, 0.0f, 0.5f, 0.0f, 0.3f, 0.0f, 0.0f, 0.6f, 0.0f, 0.0f, 0.2f } },

        { "Keys", "Funky Pluck Keys",
          { { osc1Wave, wavePulse }, { cutoff, 3000.0f }, { resonance, 0.4f }, { filterEnvAmt, 0.4f },
            { fDecay, 0.15f }, { fSustain, 0.0f }, { decay, 0.5f }, { sustain, 0.0f }, { release, 0.1f } } },

        //======================================================================
        { "Pad", "Warm Pad",
          { { osc1Wave, waveSaw }, { osc1Unison, 5 }, { osc1Detune, 0.3f },
            { osc2Wave, waveTriangle }, { osc2Octave, 1 }, { osc2Level, 0.4f },
            { filterType, filterLP24 }, { cutoff, 1500.0f }, { resonance, 0.15f }, { filterEnvAmt, 0.2f },
            { fAttack, 1.2f }, { fDecay, 2.0f }, { fSustain, 0.6f }, { fRelease, 1.8f },
            { attack, 0.8f }, { decay, 1.0f }, { sustain, 0.9f }, { release, 1.8f },
            { chorusMix, 0.4f }, { reverbMix, 0.45f }, { reverbSize, 0.8f } } },

        { "Pad", "Glass Pad",
          { { osc1Wave, waveMatched }, { osc2Wave, waveSine }, { osc2Octave, 1 }, { osc2Level, 0.3f },
            { cutoff, 7000.0f }, { lfoRate, 0.3f }, { lfoFilter, 0.25f },
            { attack, 1.2f }, { decay, 1.0f }, { sustain, 0.9f }, { release, 2.5f },
            { chorusMix, 0.3f }, { reverbMix, 0.5f }, { reverbSize, 0.85f } },
          { 1.0f, 0.0f, 0.4f, 0.0f, 0.3f, 0.0f, 0.2f, 0.0f, 0.15f, 0.0f, 0.1f } },

        { "Pad", "Dark Strings",
          { { osc1Wave, waveSaw }, { osc1Unison, 6 }, { osc1Detune, 0.25f }, { cutoff, 2200.0f },
            { attack, 0.35f }, { sustain, 0.9f }, { release, 1.2f }, { lfoRate, 5.0f }, { lfoPitch, 0.08f },
            { chorusMix, 0.4f }, { reverbMix, 0.35f } } },

        { "Pad", "Noise Sweep",
          { { osc1Level, 0.0f }, { noiseLevel, 1.0f }, { filterType, filterBP12 }, { cutoff, 800.0f },
            { resonance, 0.7f }, { lfoRate, 0.15f }, { lfoFilter, 0.6f },
            { attack, 2.0f }, { sustain, 1.0f }, { release, 3.0f }, { reverbMix, 0.6f }, { reverbSize, 0.9f } } },

        //======================================================================
        { "Pluck", "Pop Pluck",
          { { osc1Wave, waveSaw }, { osc1Unison, 3 }, { osc1Detune, 0.2f }, { filterType, filterLP24 },
            { cutoff, 300.0f }, { resonance, 0.3f }, { filterEnvAmt, 0.65f }, { fDecay, 0.22f }, { fSustain, 0.0f },
            { attack, 0.001f }, { decay, 0.45f }, { sustain, 0.0f }, { release, 0.35f },
            { delayMix, 0.25f }, { delayTime, 0.25f }, { reverbMix, 0.25f } } },

        { "Pluck", "Wood Mallet",
          { { osc1Wave, waveMatched }, { cutoff, 20000.0f }, { attack, 0.001f }, { decay, 0.6f },
            { sustain, 0.0f }, { release, 0.5f }, { reverbMix, 0.15f } },
          { 1.0f, 0.0f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f } },

        { "Pluck", "Bright Harp",
          { { osc1Wave, waveTriangle }, { osc2Wave, waveSaw }, { osc2Level, 0.25f },
            { cutoff, 1500.0f }, { filterEnvAmt, 0.5f }, { fDecay, 0.5f }, { fSustain, 0.0f },
            { attack, 0.001f }, { decay, 1.5f }, { sustain, 0.0f }, { release, 1.5f }, { reverbMix, 0.35f } } },

        //======================================================================
        { "Brass", "Synth Brass",
          { { osc1Wave, waveSaw }, { osc1Unison, 2 }, { osc1Detune, 0.15f }, { osc2Wave, waveSaw },
            { osc2Level, 0.6f }, { osc2Fine, 10.0f }, { filterType, filterLP24 }, { cutoff, 700.0f },
            { resonance, 0.15f }, { filterEnvAmt, 0.45f }, { fAttack, 0.08f }, { fDecay, 0.5f }, { fSustain, 0.5f },
            { attack, 0.05f }, { decay, 0.4f }, { sustain, 0.85f }, { release, 0.25f }, { reverbMix, 0.2f } } },
    };

    return presets;
}
