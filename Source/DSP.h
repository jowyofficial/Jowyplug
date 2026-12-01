#pragma once

#include <algorithm>
#include <cmath>
#include <juce_core/juce_core.h>

//==============================================================================
// ADSR with a linear attack and exponential decay / release.
// Decay and release times are the time to cover 99 % of the distance.
class Envelope
{
public:
    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    void setParameters (float attackSec, float decaySec, float sustainLevel, float releaseSec) noexcept
    {
        attackInc   = 1.0f / (float) std::max (1.0, attackSec * sampleRate);
        decayCoef   = std::exp (-4.6f / (float) std::max (1.0, decaySec * sampleRate));
        sustain     = std::clamp (sustainLevel, 0.0f, 1.0f);
        releaseCoef = std::exp (-4.6f / (float) std::max (1.0, releaseSec * sampleRate));
    }

    void noteOn() noexcept  { stage = Stage::attack; }
    void noteOff() noexcept { if (stage != Stage::idle) stage = Stage::release; }
    void reset() noexcept   { stage = Stage::idle; value = 0.0f; }

    bool isActive() const noexcept  { return stage != Stage::idle; }
    bool isReleasing() const noexcept { return stage == Stage::release; }
    bool isSilentSustain() const noexcept { return stage == Stage::sustain && sustain < 1.0e-4f; }
    float getValue() const noexcept { return value; }

    float next() noexcept
    {
        switch (stage)
        {
            case Stage::attack:
                value += attackInc;
                if (value >= 1.0f) { value = 1.0f; stage = Stage::decay; }
                break;

            case Stage::decay:
                value = sustain + (value - sustain) * decayCoef;
                if (value - sustain < 1.0e-4f) { value = sustain; stage = Stage::sustain; }
                break;

            case Stage::sustain:
                value = sustain;
                break;

            case Stage::release:
                value *= releaseCoef;
                if (value < 1.0e-4f) { value = 0.0f; stage = Stage::idle; }
                break;

            case Stage::idle:
                break;
        }
        return value;
    }

private:
    enum class Stage { idle, attack, decay, sustain, release };
    Stage stage = Stage::idle;
    double sampleRate = 44100.0;
    float value = 0.0f, attackInc = 0.01f, decayCoef = 0.999f, sustain = 1.0f, releaseCoef = 0.999f;
};

//==============================================================================
// Stereo state-variable filter (topology-preserving transform, Simper/Zavalishin).
class StereoSVF
{
public:
    void reset() noexcept { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.0f; }

    void setCoefficients (float cutoffHz, float resonance, double sampleRate) noexcept
    {
        const float g = std::tan (juce::MathConstants<float>::pi * cutoffHz / (float) sampleRate);
        k  = 2.0f - 1.96f * std::clamp (resonance, 0.0f, 1.0f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    struct Out { float low, band, high; };

    inline Out process (float v0, int ch) noexcept
    {
        const float v3 = v0 - ic2[ch];
        const float v1 = a1 * ic1[ch] + a2 * v3;
        const float v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
        ic1[ch] = 2.0f * v1 - ic1[ch];
        ic2[ch] = 2.0f * v2 - ic2[ch];
        return { v2, v1, v0 - k * v1 - v2 };
    }

private:
    float ic1[2] {}, ic2[2] {};
    float k = 2.0f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
};

//==============================================================================
// Simple LFO with 5 shapes. Output range -1..1.
class LFO
{
public:
    void reset (juce::Random& rng) noexcept { phase = 0.0; holdValue = rng.nextFloat() * 2.0f - 1.0f; }

    // Returns the value at the current phase, then advances by numSamples.
    float advance (float rateHz, int shape, int numSamples, double sampleRate, juce::Random& rng) noexcept
    {
        float v = 0.0f;
        const auto p = (float) phase;

        switch (shape)
        {
            case 0:  v = std::sin (juce::MathConstants<float>::twoPi * p); break;          // sine
            case 1:  v = 1.0f - 4.0f * std::abs (p - 0.5f); break;                          // triangle
            case 2:  v = 2.0f * p - 1.0f; break;                                            // saw
            case 3:  v = p < 0.5f ? 1.0f : -1.0f; break;                                    // square
            default: v = holdValue; break;                                                  // sample & hold
        }

        phase += rateHz * numSamples / sampleRate;
        if (phase >= 1.0)
        {
            phase -= std::floor (phase);
            holdValue = rng.nextFloat() * 2.0f - 1.0f;
        }
        return v;
    }

private:
    double phase = 0.0;
    float holdValue = 0.0f;
};
