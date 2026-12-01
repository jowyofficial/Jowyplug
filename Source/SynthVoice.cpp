#include "SynthVoice.h"

SynthParams::SynthParams (juce::AudioProcessorValueTreeState& s)
{
    auto get = [&s] (const juce::String& id)
    {
        auto* v = s.getRawParameterValue (id);
        jassert (v != nullptr);
        return v;
    };

    osc1 = { get (IDs::osc1Wave), get (IDs::osc1Octave), get (IDs::osc1Semi), get (IDs::osc1Fine),
             get (IDs::osc1Level), get (IDs::osc1Unison), get (IDs::osc1Detune) };
    osc2 = { get (IDs::osc2Wave), get (IDs::osc2Octave), get (IDs::osc2Semi), get (IDs::osc2Fine),
             get (IDs::osc2Level), get (IDs::osc2Unison), get (IDs::osc2Detune) };

    subLevel     = get (IDs::subLevel);
    noiseLevel   = get (IDs::noiseLevel);
    filterType   = get (IDs::filterType);
    cutoff       = get (IDs::cutoff);
    resonance    = get (IDs::resonance);
    filterEnvAmt = get (IDs::filterEnvAmt);
    keytrack     = get (IDs::keytrack);
    drive        = get (IDs::drive);
    fAttack      = get (IDs::fAttack);
    fDecay       = get (IDs::fDecay);
    fSustain     = get (IDs::fSustain);
    fRelease     = get (IDs::fRelease);
    attack       = get (IDs::attack);
    decay        = get (IDs::decay);
    sustain      = get (IDs::sustain);
    release      = get (IDs::release);
    lfoShape     = get (IDs::lfoShape);
    lfoRate      = get (IDs::lfoRate);
    lfoPitch     = get (IDs::lfoPitch);
    lfoFilter    = get (IDs::lfoFilter);
    lfoAmp       = get (IDs::lfoAmp);
    velocity     = get (IDs::velocity);
}

//==============================================================================
SynthVoice::SynthVoice (const SynthParams& params, const WaveBank& b)
    : p (params), bank (b)
{
}

void SynthVoice::resetVoiceState()
{
    for (int u = 0; u < maxUnison; ++u)
    {
        osc1.phase[u] = u == 0 ? 0.0 : rng.nextDouble();
        osc2.phase[u] = u == 0 ? 0.0 : rng.nextDouble();
    }
    subPhase = 0.0;
    svf1.reset();
    svf2.reset();
    lfo.reset (rng);
}

void SynthVoice::startNote (int midiNoteNumber, float vel, juce::SynthesiserSound*, int pitchWheel)
{
    note = midiNoteNumber;

    const float sens = p.velocity->load();
    velocityGain = (1.0f - sens) + sens * vel;

    pitchWheelMoved (pitchWheel);

    // A voice that was already sounding (stolen) keeps its envelope level to avoid clicks.
    if (! ampEnv.isActive())
    {
        resetVoiceState();
        ampEnv.reset();
        filterEnv.reset();
    }

    ampEnv.noteOn();
    filterEnv.noteOn();
}

void SynthVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnv.noteOff();
        filterEnv.noteOff();
    }
    else
    {
        ampEnv.reset();
        filterEnv.reset();
        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved (int newValue)
{
    bendSemis = 2.0f * (float) (newValue - 8192) / 8192.0f;
}

void SynthVoice::controllerMoved (int controllerNumber, int newValue)
{
    if (controllerNumber == 1)
        modWheel = (float) newValue / 127.0f;
}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    const double sr = getSampleRate();
    if (sr <= 0.0)
        return;

    // ---- Snapshot parameters
    const int   wave1   = (int) p.osc1.wave->load();
    const int   wave2   = (int) p.osc2.wave->load();
    const float level1  = p.osc1.level->load();
    const float level2  = p.osc2.level->load();
    const int   uni1    = juce::jlimit (1, maxUnison, (int) p.osc1.unison->load());
    const int   uni2    = juce::jlimit (1, maxUnison, (int) p.osc2.unison->load());
    const float tune1   = p.osc1.octave->load() * 12.0f + p.osc1.semi->load() + p.osc1.fine->load() * 0.01f;
    const float tune2   = p.osc2.octave->load() * 12.0f + p.osc2.semi->load() + p.osc2.fine->load() * 0.01f;
    const float det1    = p.osc1.detune->load();
    const float det2    = p.osc2.detune->load();
    const float sub     = p.subLevel->load();
    const float noise   = p.noiseLevel->load();
    const int   fType   = (int) p.filterType->load();
    const float cutoff  = p.cutoff->load();
    const float res     = p.resonance->load();
    const float envAmt  = p.filterEnvAmt->load();
    const float keyTrk  = p.keytrack->load();
    const float drive   = p.drive->load();
    const int   lShape  = (int) p.lfoShape->load();
    const float lRate   = p.lfoRate->load();
    const float lPitch  = p.lfoPitch->load();
    const float lFilter = p.lfoFilter->load();
    const float lAmp    = p.lfoAmp->load();

    ampEnv.setSampleRate (sr);
    filterEnv.setSampleRate (sr);
    ampEnv.setParameters (p.attack->load(), p.decay->load(), p.sustain->load(), p.release->load());
    filterEnv.setParameters (p.fAttack->load(), p.fDecay->load(), p.fSustain->load(), p.fRelease->load());

    const auto set1 = bank.get (wave1);
    const auto set2 = bank.get (wave2);
    const auto sine = bank.get (waveSine);
    if (set1 == nullptr || set2 == nullptr || sine == nullptr)
        return;

    // ---- Unison spread: detune (cents) and equal-power pan per voice
    float ratio1[maxUnison], panL1[maxUnison], panR1[maxUnison];
    float ratio2[maxUnison], panL2[maxUnison], panR2[maxUnison];

    auto setupUnison = [] (int n, float detune, float* ratio, float* panL, float* panR)
    {
        for (int u = 0; u < n; ++u)
        {
            const float spread = n > 1 ? 2.0f * (float) u / (float) (n - 1) - 1.0f : 0.0f; // -1..1
            ratio[u] = std::exp2 (spread * detune * 50.0f / 1200.0f);
            const float pan = spread * 0.8f;
            const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            panL[u] = std::cos (angle);
            panR[u] = std::sin (angle);
        }
    };

    setupUnison (uni1, det1, ratio1, panL1, panR1);
    setupUnison (uni2, det2, ratio2, panL2, panR2);

    const float gain1 = level1 / std::sqrt ((float) uni1);
    const float gain2 = level2 / std::sqrt ((float) uni2);
    const float driveGain = 1.0f + drive * 9.0f;
    const float driveNorm = 1.0f / std::sqrt (driveGain);
    const float nyquistLimit = (float) std::min (20000.0, sr * 0.45);

    float* outL = output.getWritePointer (0, startSample);
    float* outR = output.getNumChannels() > 1 ? output.getWritePointer (1, startSample) : nullptr;

    int pos = 0;
    while (pos < numSamples)
    {
        const int n = std::min (controlRate, numSamples - pos);

        // ---- Control-rate modulation
        const float lfoValue = lfo.advance (lRate, lShape, n, sr, rng);
        const float pitch = (float) note + bendSemis + lfoValue * (lPitch + modWheel * 0.5f);
        const float baseHz = 440.0f * std::exp2 ((pitch - 69.0f) / 12.0f);

        const float f1 = baseHz * std::exp2 (tune1 / 12.0f);
        const float f2 = baseHz * std::exp2 (tune2 / 12.0f);
        const float fSub = f1 * 0.5f;

        const float* t1 = set1->tableForFrequency (f1);
        const float* t2 = set2->tableForFrequency (f2);
        const float* tSub = sine->tableForFrequency (fSub);

        double inc1[maxUnison], inc2[maxUnison];
        for (int u = 0; u < uni1; ++u) inc1[u] = f1 * ratio1[u] / sr;
        for (int u = 0; u < uni2; ++u) inc2[u] = f2 * ratio2[u] / sr;
        const double incSub = fSub / sr;

        const float octaves = envAmt * filterEnvOctaves * filterEnv.getValue()
                            + lfoValue * lFilter * 3.0f
                            + keyTrk * ((float) note - 60.0f) / 12.0f;
        const float fc = juce::jlimit (20.0f, nyquistLimit, cutoff * std::exp2 (octaves));
        svf1.setCoefficients (fc, res, sr);
        svf2.setCoefficients (fc, 0.3f, sr);

        const float tremolo = 1.0f - lAmp * (0.5f + 0.5f * lfoValue);

        for (int i = 0; i < n; ++i)
        {
            float l = 0.0f, r = 0.0f;

            if (gain1 > 0.0f)
            {
                float a = 0.0f, b = 0.0f;
                for (int u = 0; u < uni1; ++u)
                {
                    const float s = WavetableSet::read (t1, osc1.phase[u]);
                    osc1.phase[u] += inc1[u];
                    if (osc1.phase[u] >= 1.0) osc1.phase[u] -= 1.0;
                    a += s * panL1[u];
                    b += s * panR1[u];
                }
                l += a * gain1;
                r += b * gain1;
            }

            if (gain2 > 0.0f)
            {
                float a = 0.0f, b = 0.0f;
                for (int u = 0; u < uni2; ++u)
                {
                    const float s = WavetableSet::read (t2, osc2.phase[u]);
                    osc2.phase[u] += inc2[u];
                    if (osc2.phase[u] >= 1.0) osc2.phase[u] -= 1.0;
                    a += s * panL2[u];
                    b += s * panR2[u];
                }
                l += a * gain2;
                r += b * gain2;
            }

            if (sub > 0.0f)
            {
                const float s = WavetableSet::read (tSub, subPhase) * sub * 0.7071f;
                subPhase += incSub;
                if (subPhase >= 1.0) subPhase -= 1.0;
                l += s;
                r += s;
            }

            if (noise > 0.0f)
            {
                const float nz = (rng.nextFloat() * 2.0f - 1.0f) * noise * 0.7071f;
                l += nz;
                r += nz;
            }

            if (drive > 0.0f)
            {
                l = std::tanh (l * driveGain) * driveNorm;
                r = std::tanh (r * driveGain) * driveNorm;
            }

            switch (fType)
            {
                case filterLP24:
                    l = svf2.process (svf1.process (l, 0).low, 0).low;
                    r = svf2.process (svf1.process (r, 1).low, 1).low;
                    break;
                case filterHP12:
                    l = svf1.process (l, 0).high;
                    r = svf1.process (r, 1).high;
                    break;
                case filterBP12:
                    l = svf1.process (l, 0).band;
                    r = svf1.process (r, 1).band;
                    break;
                default:
                    l = svf1.process (l, 0).low;
                    r = svf1.process (r, 1).low;
                    break;
            }

            filterEnv.next();
            const float g = ampEnv.next() * velocityGain * tremolo * 0.5f;

            if (outR != nullptr)
            {
                outL[pos + i] += l * g;
                outR[pos + i] += r * g;
            }
            else
            {
                outL[pos + i] += (l + r) * 0.5f * g;
            }
        }

        pos += n;

        if (! ampEnv.isActive() || ampEnv.isSilentSustain())
        {
            ampEnv.reset();
            filterEnv.reset();
            clearCurrentNote();
            break;
        }
    }
}
