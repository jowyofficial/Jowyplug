#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>

#include "Parameters.h"

//==============================================================================
// A band-limited wavetable built from harmonic amplitudes.
// One table per octave band, each holding only harmonics below Nyquist for the
// highest note in that band, so the oscillator never aliases.
class WavetableSet
{
public:
    static constexpr int tableSize = 2048; // must be a power of two
    static constexpr int numBands  = 10;

    // Band b serves fundamentals up to topFreq(b): 40, 80, ... 20480 Hz.
    static float topFreq (int band) noexcept { return 40.0f * (float) (1 << band); }

    WavetableSet (const std::vector<float>& harmonicAmps, double sampleRate)
    {
        static const std::vector<float> sine = []
        {
            std::vector<float> s ((size_t) tableSize);
            for (int n = 0; n < tableSize; ++n)
                s[(size_t) n] = (float) std::sin (2.0 * 3.14159265358979323846 * n / tableSize);
            return s;
        }();

        float norm = 1.0f;

        for (int b = 0; b < numBands; ++b)
        {
            auto& t = tables[(size_t) b];
            t.assign ((size_t) tableSize + 1, 0.0f);

            int maxH = (int) std::floor (sampleRate * 0.5 * 0.95 / topFreq (b));
            maxH = std::clamp (maxH, 1, tableSize / 2 - 1);
            maxH = std::min (maxH, (int) harmonicAmps.size());

            for (int h = 1; h <= maxH; ++h)
            {
                const float a = harmonicAmps[(size_t) h - 1];
                if (a == 0.0f)
                    continue;

                for (int n = 0; n < tableSize; ++n)
                    t[(size_t) n] += a * sine[(size_t) ((h * n) & (tableSize - 1))];
            }

            // Normalise every band with the factor of the richest band (band 0),
            // so the level stays the same across the keyboard.
            if (b == 0)
            {
                float peak = 0.0f;
                for (int n = 0; n < tableSize; ++n)
                    peak = std::max (peak, std::abs (t[(size_t) n]));
                norm = peak > 1.0e-6f ? 1.0f / peak : 1.0f;
            }

            for (int n = 0; n < tableSize; ++n)
                t[(size_t) n] *= norm;

            t[(size_t) tableSize] = t[0]; // guard point for interpolation
        }
    }

    const float* tableForFrequency (float freq) const noexcept
    {
        int b = 0;
        while (b < numBands - 1 && freq > topFreq (b))
            ++b;
        return tables[(size_t) b].data();
    }

    // phase must be in [0, 1)
    static inline float read (const float* t, double phase) noexcept
    {
        const double pos = phase * tableSize;
        const int i = (int) pos;
        const float frac = (float) (pos - (double) i);
        return t[i] + frac * (t[i + 1] - t[i]);
    }

private:
    std::array<std::vector<float>, numBands> tables;
};

//==============================================================================
// Harmonic recipes for the classic waveforms.
inline std::vector<float> harmonicsForWave (int wave)
{
    constexpr int maxHarmonics = WavetableSet::tableSize / 2 - 1;
    constexpr float pi = 3.14159265358979323846f;
    std::vector<float> h ((size_t) maxHarmonics, 0.0f);

    switch (wave)
    {
        case waveSine:
            h[0] = 1.0f;
            break;

        case waveTriangle:
            for (int k = 1; k <= maxHarmonics; k += 2)
                h[(size_t) k - 1] = (((k - 1) / 2) % 2 == 0 ? 1.0f : -1.0f) / (float) (k * k);
            break;

        case waveSaw:
            for (int k = 1; k <= maxHarmonics; ++k)
                h[(size_t) k - 1] = (k % 2 == 1 ? 1.0f : -1.0f) / (float) k;
            break;

        case waveSquare:
            for (int k = 1; k <= maxHarmonics; k += 2)
                h[(size_t) k - 1] = 1.0f / (float) k;
            break;

        case wavePulse: // 25 % duty cycle
            for (int k = 1; k <= maxHarmonics; ++k)
                h[(size_t) k - 1] = std::sin (pi * (float) k * 0.25f) / (float) k;
            break;

        default:
            h[0] = 1.0f;
            break;
    }

    return h;
}

//==============================================================================
// Holds the wavetables for every waveform. The audio thread reads them with
// atomic shared_ptr loads; the message thread swaps in new ones (e.g. after a
// sound match) without blocking audio.
class WaveBank
{
public:
    WaveBank()
    {
        matchedHarmonics = { 1.0f };
        prepare (44100.0);
    }

    void prepare (double newSampleRate)
    {
        sampleRate.store (newSampleRate);

        for (int w = 0; w < waveMatched; ++w)
            std::atomic_store (&sets[(size_t) w],
                               std::shared_ptr<const WavetableSet> (std::make_shared<WavetableSet> (harmonicsForWave (w), newSampleRate)));

        rebuildMatched();
    }

    void setMatchedHarmonics (std::vector<float> harmonics)
    {
        if (harmonics.empty())
            harmonics = { 1.0f };

        {
            const std::lock_guard<std::mutex> lock (mutex);
            matchedHarmonics = std::move (harmonics);
        }

        rebuildMatched();
        ++version;
    }

    std::vector<float> getMatchedHarmonics() const
    {
        const std::lock_guard<std::mutex> lock (mutex);
        return matchedHarmonics;
    }

    std::shared_ptr<const WavetableSet> get (int wave) const
    {
        return std::atomic_load (&sets[(size_t) std::clamp (wave, 0, numWaves - 1)]);
    }

    int getVersion() const noexcept { return version.load(); }

private:
    void rebuildMatched()
    {
        std::vector<float> h;
        {
            const std::lock_guard<std::mutex> lock (mutex);
            h = matchedHarmonics;
        }

        std::atomic_store (&sets[(size_t) waveMatched],
                           std::shared_ptr<const WavetableSet> (std::make_shared<WavetableSet> (h, sampleRate.load())));
    }

    std::array<std::shared_ptr<const WavetableSet>, numWaves> sets;
    std::vector<float> matchedHarmonics;
    mutable std::mutex mutex;
    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<int> version { 0 };
};
