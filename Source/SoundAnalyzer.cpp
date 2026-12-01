#include "SoundAnalyzer.h"
#include "Parameters.h"

#include <juce_dsp/juce_dsp.h>
#include <numeric>

namespace
{
    constexpr int maxHarmonics = 64;

    // Hann-windowed magnitude spectrum of x[0..len), zero padded to 2^order.
    std::vector<float> magnitudeSpectrum (const float* x, int len, int order)
    {
        const int n = 1 << order;
        len = std::min (len, n);

        std::vector<float> data ((size_t) n * 2, 0.0f);
        for (int i = 0; i < len; ++i)
        {
            const float w = len > 1 ? 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (len - 1)) : 1.0f;
            data[(size_t) i] = x[i] * w;
        }

        juce::dsp::FFT fft (order);
        fft.performFrequencyOnlyForwardTransform (data.data());
        data.resize ((size_t) n / 2 + 1);
        return data;
    }

    int orderFor (int length, int minOrder, int maxOrder)
    {
        int order = minOrder;
        while (order < maxOrder && (1 << order) < length)
            ++order;
        return order;
    }

    // Least-squares slope of the envelope in dB per second over [from, to).
    float dbSlope (const std::vector<float>& env, int from, int to, float hopSec, float floorLevel)
    {
        double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (int i = std::max (0, from); i < std::min ((int) env.size(), to); ++i)
        {
            if (env[(size_t) i] <= floorLevel)
                continue;
            const double x = i * (double) hopSec;
            const double y = 20.0 * std::log10 ((double) env[(size_t) i]);
            n += 1; sx += x; sy += y; sxx += x * x; sxy += x * y;
        }

        if (n < 3)
            return 0.0f;

        const double denom = n * sxx - sx * sx;
        return denom != 0.0 ? (float) ((n * sxy - sx * sy) / denom) : 0.0f;
    }

    float meanOf (const std::vector<float>& v, int from, int to)
    {
        from = std::max (0, from);
        to = std::min ((int) v.size(), to);
        if (to <= from)
            return 0.0f;
        return std::accumulate (v.begin() + from, v.begin() + to, 0.0f) / (float) (to - from);
    }

    juce::String secText (float s)
    {
        return s < 1.0f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, 2) + " s";
    }
}

//==============================================================================
juce::String SoundAnalyzer::noteName (int midiNote)
{
    if (midiNote < 0)
        return "-";
    // Logic Pro naming: MIDI 60 = C3
    return juce::MidiMessage::getMidiNoteName (midiNote, true, true, 3);
}

float SoundAnalyzer::detectPitch (const float* x, int len, double sr, float minHz, float maxHz, float& confidence)
{
    confidence = 0.0f;

    const int tauMin = std::max (2, (int) std::floor (sr / maxHz));
    const int tauMax = std::min ((int) std::ceil (sr / minHz), len / 2);
    const int w = std::min (len - tauMax - 2, 4096);

    if (tauMax <= tauMin + 2 || w < 32)
        return 0.0f;

    std::vector<float> d ((size_t) tauMax + 2, 0.0f), cmnd ((size_t) tauMax + 2, 1.0f);

    for (int tau = 1; tau <= tauMax + 1; ++tau)
    {
        float sum = 0.0f;
        for (int j = 0; j < w; ++j)
        {
            const float diff = x[j] - x[j + tau];
            sum += diff * diff;
        }
        d[(size_t) tau] = sum;
    }

    double running = 0.0;
    for (int tau = 1; tau <= tauMax + 1; ++tau)
    {
        running += d[(size_t) tau];
        cmnd[(size_t) tau] = running > 0.0 ? (float) (d[(size_t) tau] * tau / running) : 1.0f;
    }

    int best = -1;
    for (int tau = tauMin; tau <= tauMax; ++tau)
    {
        if (cmnd[(size_t) tau] < 0.15f)
        {
            while (tau + 1 <= tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                ++tau;
            best = tau;
            break;
        }
    }

    if (best < 0)
    {
        int argMin = tauMin;
        for (int tau = tauMin; tau <= tauMax; ++tau)
            if (cmnd[(size_t) tau] < cmnd[(size_t) argMin])
                argMin = tau;

        if (cmnd[(size_t) argMin] > 0.35f)
            return 0.0f;
        best = argMin;
    }

    const float s0 = cmnd[(size_t) best - 1], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) best + 1];
    const float denom = s0 - 2.0f * s1 + s2;
    const float shift = denom != 0.0f ? juce::jlimit (-1.0f, 1.0f, 0.5f * (s0 - s2) / denom) : 0.0f;

    confidence = juce::jlimit (0.0f, 1.0f, 1.0f - s1);
    return (float) (sr / ((double) best + shift));
}

//==============================================================================
AnalysisResult SoundAnalyzer::analyse (const juce::AudioBuffer<float>& audio, double sr)
{
    AnalysisResult r;

    const int numCh = audio.getNumChannels();
    const int total = audio.getNumSamples();

    if (numCh == 0 || total < (int) (sr * 0.05))
    {
        r.message = "The clip is too short - select at least 50 ms.";
        return r;
    }

    std::vector<float> mono ((size_t) total, 0.0f);
    for (int ch = 0; ch < numCh; ++ch)
    {
        const float* src = audio.getReadPointer (ch);
        for (int i = 0; i < total; ++i)
            mono[(size_t) i] += src[i] / (float) numCh;
    }

    //==========================================================================
    // 1. Amplitude envelope (RMS, 5 ms hop)
    const int hop = std::max (1, (int) (sr * 0.005));
    const float hopSec = (float) hop / (float) sr;
    const int win = hop * 2;
    const int numFrames = std::max (1, (total - win) / hop + 1);

    std::vector<float> env ((size_t) numFrames, 0.0f);
    for (int f = 0; f < numFrames; ++f)
    {
        double sum = 0.0;
        const int s0 = f * hop;
        const int s1 = std::min (total, s0 + win);
        for (int i = s0; i < s1; ++i)
            sum += (double) mono[(size_t) i] * mono[(size_t) i];
        env[(size_t) f] = (float) std::sqrt (sum / std::max (1, s1 - s0));
    }

    const int peakFrame = (int) (std::max_element (env.begin(), env.end()) - env.begin());
    const float peak = env[(size_t) peakFrame];

    if (peak < 1.0e-4f)
    {
        r.message = "The selection is silent.";
        return r;
    }

    int onsetFrame = peakFrame;
    while (onsetFrame > 0 && env[(size_t) onsetFrame - 1] > peak * 0.1f)
        --onsetFrame;

    int f90 = onsetFrame;
    while (f90 < peakFrame && env[(size_t) f90] < 0.9f * peak)
        ++f90;

    r.attack = juce::jlimit (0.001f, 10.0f, (float) (f90 - onsetFrame) * hopSec * 1.25f);

    const float floorLevel = peak * 0.003f; // -50 dB
    int endFrame = peakFrame;
    while (endFrame < numFrames - 1 && env[(size_t) endFrame] > floorLevel)
        ++endFrame;

    const bool reachedClipEnd = endFrame >= numFrames - 1;
    const int activeFrames = std::max (1, endFrame - peakFrame);
    const float activeSec = (float) activeFrames * hopSec;

    const float sMid  = meanOf (env, peakFrame + activeFrames / 4, peakFrame + activeFrames / 2) / peak;
    const float sLate = meanOf (env, peakFrame + activeFrames / 2, peakFrame + (activeFrames * 3) / 4) / peak;

    r.sustained = activeSec > 0.25f && sLate > 0.08f && sLate / std::max (sMid, 1.0e-6f) > 0.75f;

    if (r.sustained)
    {
        r.sustain = juce::jlimit (0.0f, 1.0f, sLate);

        const float target = r.sustain + 0.1f * (1.0f - r.sustain);
        int f = peakFrame;
        while (f < endFrame && env[(size_t) f] / peak > target)
            ++f;
        r.decay = juce::jlimit (0.01f, 10.0f, (float) (f - peakFrame) * hopSec * 2.0f);

        // Release: the final fall from the sustain level
        int g = endFrame;
        while (g > peakFrame && env[(size_t) g] < 0.7f * r.sustain * peak)
            --g;

        const float slope = dbSlope (env, g, endFrame + 1, hopSec, floorLevel);
        if (endFrame - g >= 3 && slope < -1.0f)
            r.release = juce::jlimit (0.02f, 10.0f, 40.0f / -slope);
        else
            r.release = reachedClipEnd ? 0.3f : 0.05f;
    }
    else
    {
        // Decaying sound (pluck, piano, bell, drum): fit an exponential decay.
        r.sustain = 0.0f;
        const float slope = dbSlope (env, peakFrame, endFrame + 1, hopSec, floorLevel);
        const float decaySec = slope < -0.5f ? 40.0f / -slope : activeSec;
        r.decay = juce::jlimit (0.02f, 15.0f, decaySec);
        r.release = juce::jlimit (0.02f, 15.0f, decaySec * 0.8f);
    }

    const int onsetSample = onsetFrame * hop;
    const int peakSample = peakFrame * hop;
    const int endSample = std::min (total, endFrame * hop + win);
    const int activeSamples = std::max (1, endSample - peakSample);

    //==========================================================================
    // 2. Pitch (YIN) on a steady part of the note
    const int steadyStart = std::min (total - 1,
        peakSample + (r.sustained ? std::max ((int) (0.02 * sr), (int) (activeSamples * 0.15))
                                  : (int) (0.01 * sr)));

    {
        const int pitchLen = std::min (total - steadyStart, (int) (sr / 30.0) + 4096 + 4);
        float conf = 0.0f;
        const float f0 = detectPitch (mono.data() + steadyStart, pitchLen, sr, 30.0f, 2000.0f, conf);

        if (f0 > 0.0f && conf > 0.6f)
        {
            r.pitched = true;
            r.fundamentalHz = f0;
            r.pitchConfidence = conf;
            const float midi = 69.0f + 12.0f * std::log2 (f0 / 440.0f);
            r.rootNote = juce::jlimit (0, 127, juce::roundToInt (midi));
            r.centsOffset = (midi - (float) r.rootNote) * 100.0f;
        }
    }

    //==========================================================================
    // 3. Harmonic spectrum and noise content
    const float topLimit = (float) std::min (20000.0, sr * 0.5 * 0.95);

    if (r.pitched)
    {
        const int wanted = r.sustained ? 16384 : (int) juce::jlimit (2048.0, 8192.0, 0.04 * sr);
        const int len = std::max (256, std::min (wanted, endSample - steadyStart));
        const int avail = std::min (len, total - steadyStart);
        const int order = orderFor (std::max (avail, 2048), 11, 15);
        const auto mags = magnitudeSpectrum (mono.data() + steadyStart, avail, order);
        const float binHz = (float) sr / (float) (1 << order);
        const float f0 = r.fundamentalHz;
        const int numBins = (int) mags.size();

        r.harmonics.assign (maxHarmonics, 0.0f);
        double harmonicEnergy = 0.0;
        std::vector<bool> counted ((size_t) numBins, false);

        for (int k = 1; k <= maxHarmonics; ++k)
        {
            const float fk = f0 * (float) k;
            if (fk > topLimit)
                break;

            const float c = fk / binHz;
            const float span = std::max (2.0f, 0.2f * f0 / binHz);
            const int lo = std::max (1, (int) std::floor (c - span));
            const int hi = std::min (numBins - 1, (int) std::ceil (c + span));

            float best = 0.0f;
            int bestBin = lo;
            for (int b = lo; b <= hi; ++b)
                if (mags[(size_t) b] > best) { best = mags[(size_t) b]; bestBin = b; }

            r.harmonics[(size_t) k - 1] = best;

            for (int b = std::max (1, bestBin - 2); b <= std::min (numBins - 1, bestBin + 2); ++b)
            {
                if (! counted[(size_t) b])
                {
                    harmonicEnergy += (double) mags[(size_t) b] * mags[(size_t) b];
                    counted[(size_t) b] = true;
                }
            }
        }

        double totalEnergy = 0.0;
        const int topBin = std::min (numBins - 1, (int) (topLimit / binHz));
        for (int b = 1; b <= topBin; ++b)
            totalEnergy += (double) mags[(size_t) b] * mags[(size_t) b];

        r.harmonicRatio = totalEnergy > 0.0 ? (float) (harmonicEnergy / totalEnergy) : 1.0f;

        const float maxAmp = *std::max_element (r.harmonics.begin(), r.harmonics.end());
        if (maxAmp > 0.0f)
            for (auto& h : r.harmonics)
                h = (h / maxAmp < 0.001f) ? 0.0f : h / maxAmp;

        // Trim trailing zero harmonics
        while (r.harmonics.size() > 1 && r.harmonics.back() == 0.0f)
            r.harmonics.pop_back();

        const float hr = juce::jlimit (0.05f, 1.0f, r.harmonicRatio);
        r.noiseLevel = juce::jlimit (0.0f, 1.0f, 0.5f * std::sqrt ((1.0f - hr) / hr) - 0.15f);
    }
    else
    {
        r.noiseLevel = 0.8f;
    }

    //==========================================================================
    // 4. Brightness over time (spectral centroid) -> filter + filter envelope
    {
        const int cOrder = 11;
        const int cLen = 1 << cOrder;
        const int cHop = std::max (1, (int) (sr * 0.01));
        std::vector<float> centroids;
        std::vector<int> starts;

        float prev = 0.0f;
        for (int s = onsetSample; s + cLen / 2 < endSample && centroids.size() < 800; s += cHop)
        {
            const int len = std::min (cLen, total - s);
            const auto mags = magnitudeSpectrum (mono.data() + s, len, cOrder);
            const float binHz = (float) sr / (float) cLen;
            double num = 0.0, den = 0.0;
            for (size_t b = 1; b < mags.size(); ++b)
            {
                const float f = (float) b * binHz;
                if (f > topLimit) break;
                num += (double) f * mags[b];
                den += mags[b];
            }
            const float c = den > 1.0e-6 ? (float) (num / den) : prev;
            centroids.push_back (c);
            starts.push_back (s);
            prev = c;
        }

        auto meanCentroid = [&] (int fromSample, int toSample)
        {
            double sum = 0.0; int n = 0;
            for (size_t i = 0; i < centroids.size(); ++i)
                if (starts[i] >= fromSample && starts[i] < toSample) { sum += centroids[i]; ++n; }
            return n > 0 ? (float) (sum / n) : -1.0f;
        };

        float early = meanCentroid (peakSample - cHop, peakSample + (int) (0.04 * sr));
        float late  = meanCentroid (peakSample + (int) (activeSamples * 0.4), peakSample + (int) (activeSamples * 0.6));
        if (early <= 0.0f && ! centroids.empty()) early = centroids.front();
        if (late <= 0.0f) late = early;

        r.brightnessEarlyHz = early;
        r.brightnessLateHz = late;

        const float ratio = (early > 0.0f && late > 0.0f) ? early / late : 1.0f;

        // When does the brightness settle?
        float settleSec = 0.3f;
        for (size_t i = 0; i < centroids.size(); ++i)
        {
            if (starts[i] > peakSample && centroids[i] <= late + 0.2f * (early - late))
            {
                settleSec = (float) (starts[i] - peakSample) / (float) sr;
                break;
            }
        }

        if (r.pitched)
        {
            if (ratio > 1.25f)
            {
                // Highest significant harmonic decides how far the filter must open at the peak.
                int topHarmonic = 1;
                for (size_t k = 0; k < r.harmonics.size(); ++k)
                    if (r.harmonics[k] > 0.05f) topHarmonic = (int) k + 1;

                const float peakCut = juce::jlimit (1000.0f, 20000.0f, std::max (2000.0f, r.fundamentalHz * (float) topHarmonic * 3.0f));
                const float lateCut = std::max (peakCut / std::pow (ratio, 1.5f), r.fundamentalHz * 1.2f);

                r.filterType = 0;
                r.filterEnvAmt = juce::jlimit (0.0f, 1.0f, std::log2 (peakCut / lateCut) / filterEnvOctaves);
                r.keytrack = 1.0f;
                // Cutoff parameter is relative to note 60 because keytracking is on.
                r.cutoff = juce::jlimit (20.0f, 20000.0f, lateCut / std::exp2 (((float) r.rootNote - 60.0f) / 12.0f));
                r.filterDecay = juce::jlimit (0.02f, 10.0f, settleSec * 2.5f);
            }
            else
            {
                r.filterType = 0;
                r.cutoff = 20000.0f;
                r.filterEnvAmt = 0.0f;
                r.keytrack = 0.0f;
            }
        }
        else
        {
            // Unpitched (noise, hats, snares, breaths): low-pass shaped noise.
            const float lateCut = juce::jlimit (100.0f, 20000.0f, late * 1.5f);
            const float peakCut = juce::jlimit (lateCut, 20000.0f, early * 1.5f);
            r.filterType = 0;
            r.resonance = 0.15f;
            r.cutoff = lateCut;
            r.filterEnvAmt = ratio > 1.25f ? juce::jlimit (0.0f, 1.0f, std::log2 (peakCut / lateCut) / filterEnvOctaves) : 0.0f;
            r.keytrack = 0.0f;
            r.filterDecay = juce::jlimit (0.02f, 10.0f, settleSec * 2.5f);
        }
    }

    //==========================================================================
    // 5. Vibrato (pitch track over the sustain part)
    if (r.pitched && r.sustained)
    {
        const int from = peakSample + (int) (0.1 * sr);
        const int to = endSample - (int) (0.1 * sr);

        if (to - from > (int) (0.5 * sr))
        {
            const float f0 = r.fundamentalHz;
            const int frameHop = std::max ((int) (0.01 * sr), (to - from) / 400);
            const int len = (int) (sr / (f0 / 1.3f)) + std::max (1024, (int) (3.0 * sr / f0)) + 4;
            std::vector<float> cents;

            for (int s = from; s + len < std::min (to, total); s += frameHop)
            {
                float conf = 0.0f;
                const float f = detectPitch (mono.data() + s, len, sr, f0 / 1.3f, f0 * 1.3f, conf);
                if (f > 0.0f && conf > 0.5f)
                    cents.push_back (1200.0f * std::log2 (f / f0));
            }

            if (cents.size() >= 30)
            {
                // Remove a linear trend, then measure the wobble.
                const double n = (double) cents.size();
                double sx = 0, sy = 0, sxx = 0, sxy = 0;
                for (size_t i = 0; i < cents.size(); ++i)
                {
                    sx += (double) i; sy += cents[i]; sxx += (double) i * i; sxy += (double) i * cents[i];
                }
                const double den = n * sxx - sx * sx;
                const double slope = den != 0.0 ? (n * sxy - sx * sy) / den : 0.0;
                const double icpt = (sy - slope * sx) / n;

                double var = 0.0;
                int crossings = 0;
                float prevDev = 0.0f;
                for (size_t i = 0; i < cents.size(); ++i)
                {
                    const float dev = cents[i] - (float) (icpt + slope * (double) i);
                    var += (double) dev * dev;
                    if (i > 0 && ((dev > 0.0f) != (prevDev > 0.0f)))
                        ++crossings;
                    prevDev = dev;
                }

                const float stdCents = (float) std::sqrt (var / n);
                const float durationSec = (float) (cents.size() * (size_t) frameHop) / (float) sr;
                const float rate = (float) crossings * 0.5f / std::max (0.01f, durationSec);

                if (stdCents > 6.0f && rate >= 2.0f && rate <= 10.0f)
                {
                    r.vibratoDepthSemis = juce::jlimit (0.0f, 2.0f, stdCents * 1.4142f / 100.0f);
                    r.vibratoRateHz = rate;
                }
            }
        }
    }

    //==========================================================================
    // 6. Stereo width -> chorus
    if (numCh >= 2)
    {
        const float* L = audio.getReadPointer (0);
        const float* R = audio.getReadPointer (1);
        double mid = 0.0, side = 0.0;
        for (int i = onsetSample; i < endSample; ++i)
        {
            const double m = 0.5 * (L[i] + R[i]);
            const double s = 0.5 * (L[i] - R[i]);
            mid += m * m;
            side += s * s;
        }
        r.stereoWidth = mid > 0.0 ? (float) std::sqrt (side / mid) : 0.0f;
        r.chorusMix = juce::jlimit (0.0f, 0.7f, (r.stereoWidth - 0.05f) * 1.5f);
    }

    //==========================================================================
    // Report
    juce::StringArray lines;
    if (r.pitched)
        lines.add ("Pitch: " + juce::String (r.fundamentalHz, 1) + " Hz = " + noteName (r.rootNote)
                   + " (" + (r.centsOffset >= 0 ? "+" : "") + juce::String (juce::roundToInt (r.centsOffset)) + " ct), "
                   + juce::String ((int) r.harmonics.size()) + " harmonics");
    else
        lines.add ("No clear pitch - matched as filtered noise");

    lines.add ("Envelope: A " + secText (r.attack) + "  D " + secText (r.decay)
               + "  S " + juce::String (juce::roundToInt (r.sustain * 100.0f)) + "%  R " + secText (r.release)
               + (r.sustained ? "" : "  (decaying)"));

    lines.add ("Brightness: " + juce::String (juce::roundToInt (r.brightnessEarlyHz)) + " Hz -> "
               + juce::String (juce::roundToInt (r.brightnessLateHz)) + " Hz"
               + (r.filterEnvAmt > 0.0f ? "  (filter sweep)" : ""));

    juce::String extra;
    if (r.noiseLevel > 0.0f && r.pitched) extra << "Noise " << juce::roundToInt (r.noiseLevel * 100.0f) << "%  ";
    if (r.vibratoDepthSemis > 0.0f) extra << "Vibrato " << juce::String (r.vibratoRateHz, 1) << " Hz / "
                                          << juce::roundToInt (r.vibratoDepthSemis * 100.0f) << " ct  ";
    if (r.chorusMix > 0.0f) extra << "Stereo width -> chorus " << juce::roundToInt (r.chorusMix * 100.0f) << "%";
    if (extra.isNotEmpty())
        lines.add (extra.trim());

    r.summary = lines.joinIntoString ("\n");
    r.ok = true;
    return r;
}
