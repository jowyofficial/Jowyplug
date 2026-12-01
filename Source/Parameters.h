#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// All parameter IDs in one place, so the engine, the editor and the presets agree.
namespace IDs
{
#define SM_PARAM(name) inline const juce::String name { #name };
    SM_PARAM (osc1Wave) SM_PARAM (osc1Octave) SM_PARAM (osc1Semi) SM_PARAM (osc1Fine)
    SM_PARAM (osc1Level) SM_PARAM (osc1Unison) SM_PARAM (osc1Detune)

    SM_PARAM (osc2Wave) SM_PARAM (osc2Octave) SM_PARAM (osc2Semi) SM_PARAM (osc2Fine)
    SM_PARAM (osc2Level) SM_PARAM (osc2Unison) SM_PARAM (osc2Detune)

    SM_PARAM (subLevel) SM_PARAM (noiseLevel)

    SM_PARAM (filterType) SM_PARAM (cutoff) SM_PARAM (resonance)
    SM_PARAM (filterEnvAmt) SM_PARAM (keytrack) SM_PARAM (drive)

    SM_PARAM (fAttack) SM_PARAM (fDecay) SM_PARAM (fSustain) SM_PARAM (fRelease)
    SM_PARAM (attack) SM_PARAM (decay) SM_PARAM (sustain) SM_PARAM (release)

    SM_PARAM (lfoShape) SM_PARAM (lfoRate) SM_PARAM (lfoPitch) SM_PARAM (lfoFilter) SM_PARAM (lfoAmp)

    SM_PARAM (chorusMix) SM_PARAM (delayMix) SM_PARAM (delayTime) SM_PARAM (delayFeedback)
    SM_PARAM (reverbMix) SM_PARAM (reverbSize)

    SM_PARAM (velocity) SM_PARAM (gain)
#undef SM_PARAM
}

enum WaveIndex
{
    waveSine = 0,
    waveTriangle,
    waveSaw,
    waveSquare,
    wavePulse,
    waveMatched,
    numWaves
};

enum FilterTypeIndex
{
    filterLP12 = 0,
    filterLP24,
    filterHP12,
    filterBP12
};

inline const juce::StringArray waveNames { "Sine", "Triangle", "Saw", "Square", "Pulse", "Matched" };
inline const juce::StringArray filterTypeNames { "LP 12", "LP 24", "HP 12", "BP 12" };
inline const juce::StringArray lfoShapeNames { "Sine", "Triangle", "Saw", "Square", "S&H" };

// Filter envelope amount 1.0 sweeps the cutoff by this many octaves.
constexpr float filterEnvOctaves = 7.0f;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
