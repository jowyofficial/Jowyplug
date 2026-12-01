#include "Parameters.h"

namespace
{
    using namespace juce;

    using ToText   = std::function<String (float, int)>;
    using FromText = std::function<float (const String&)>;

    NormalisableRange<float> logRange (float min, float max)
    {
        return { min, max,
                 [] (float start, float end, float norm)  { return start * std::pow (end / start, norm); },
                 [] (float start, float end, float value) { return std::log (value / start) / std::log (end / start); } };
    }

    // ---- value -> text
    String timeText (float s, int)
    {
        return s < 1.0f ? String (roundToInt (s * 1000.0f)) + " ms"
                        : String (s, 2) + " s";
    }

    String hzText (float hz, int)
    {
        if (hz >= 1000.0f) return String (hz / 1000.0f, 2) + " kHz";
        return String (hz, hz < 10.0f ? 2 : (hz < 100.0f ? 1 : 0)) + " Hz";
    }

    String pctText (float v, int)     { return String (roundToInt (v * 100.0f)) + " %"; }
    String bipolarText (float v, int) { return (v > 0.0f ? "+" : "") + String (roundToInt (v * 100.0f)) + " %"; }
    String centText (float v, int)    { return (v > 0.0f ? "+" : "") + String (roundToInt (v)) + " ct"; }
    String semiText (float v, int)    { return String (v, 2) + " st"; }
    String dbText (float v, int)      { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; }

    // ---- text -> value (accepts "250 ms", "1.2 s", "2.5 kHz", "40 %", ...)
    float parseTime (const String& t)
    {
        const auto v = t.retainCharacters ("0123456789.-").getFloatValue();
        return t.containsIgnoreCase ("ms") ? v / 1000.0f : v;
    }

    float parseHz (const String& t)
    {
        const auto v = t.retainCharacters ("0123456789.-").getFloatValue();
        return t.containsIgnoreCase ("k") ? v * 1000.0f : v;
    }

    float parsePct (const String& t)    { return t.retainCharacters ("0123456789.-").getFloatValue() / 100.0f; }
    float parsePlain (const String& t)  { return t.retainCharacters ("0123456789.-").getFloatValue(); }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const String& id, const String& name, NormalisableRange<float> range,
                               float def, ToText toText, FromText fromText)
    {
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes().withStringFromValueFunction (std::move (toText))
                                           .withValueFromStringFunction (std::move (fromText))));
    };

    auto addInt = [&layout] (const String& id, const String& name, int min, int max, int def)
    {
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, min, max, def));
    };

    auto addChoice = [&layout] (const String& id, const String& name, const StringArray& choices, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def));
    };

    const NormalisableRange<float> unit (0.0f, 1.0f);
    const NormalisableRange<float> bipolar (-1.0f, 1.0f);

    // ---- Oscillators
    for (int osc = 1; osc <= 2; ++osc)
    {
        const bool first = osc == 1;
        const String p = "Osc " + String (osc) + " ";

        addChoice (first ? IDs::osc1Wave   : IDs::osc2Wave,   p + "Wave", waveNames, waveSaw);
        addInt    (first ? IDs::osc1Octave : IDs::osc2Octave, p + "Octave", -3, 3, 0);
        addInt    (first ? IDs::osc1Semi   : IDs::osc2Semi,   p + "Semi", -12, 12, 0);
        addFloat  (first ? IDs::osc1Fine   : IDs::osc2Fine,   p + "Fine", { -100.0f, 100.0f }, 0.0f, centText, parsePlain);
        addFloat  (first ? IDs::osc1Level  : IDs::osc2Level,  p + "Level", unit, first ? 0.8f : 0.0f, pctText, parsePct);
        addInt    (first ? IDs::osc1Unison : IDs::osc2Unison, p + "Unison", 1, 7, 1);
        addFloat  (first ? IDs::osc1Detune : IDs::osc2Detune, p + "Detune", unit, 0.25f, pctText, parsePct);
    }

    addFloat (IDs::subLevel,   "Sub Level",   unit, 0.0f, pctText, parsePct);
    addFloat (IDs::noiseLevel, "Noise Level", unit, 0.0f, pctText, parsePct);

    // ---- Filter
    addChoice (IDs::filterType, "Filter Type", filterTypeNames, filterLP12);
    addFloat  (IDs::cutoff, "Cutoff", logRange (20.0f, 20000.0f), 8000.0f, hzText, parseHz);
    addFloat  (IDs::resonance, "Resonance", unit, 0.1f, pctText, parsePct);
    addFloat  (IDs::filterEnvAmt, "Filter Env Amount", bipolar, 0.0f, bipolarText, parsePct);
    addFloat  (IDs::keytrack, "Key Tracking", unit, 0.0f, pctText, parsePct);
    addFloat  (IDs::drive, "Drive", unit, 0.0f, pctText, parsePct);

    // ---- Envelopes
    addFloat (IDs::fAttack,  "Filter Attack",  logRange (0.001f, 10.0f), 0.001f, timeText, parseTime);
    addFloat (IDs::fDecay,   "Filter Decay",   logRange (0.005f, 20.0f), 0.4f,   timeText, parseTime);
    addFloat (IDs::fSustain, "Filter Sustain", unit, 0.5f, pctText, parsePct);
    addFloat (IDs::fRelease, "Filter Release", logRange (0.005f, 20.0f), 0.3f,   timeText, parseTime);

    addFloat (IDs::attack,  "Amp Attack",  logRange (0.001f, 10.0f), 0.005f, timeText, parseTime);
    addFloat (IDs::decay,   "Amp Decay",   logRange (0.005f, 20.0f), 0.3f,   timeText, parseTime);
    addFloat (IDs::sustain, "Amp Sustain", unit, 0.8f, pctText, parsePct);
    addFloat (IDs::release, "Amp Release", logRange (0.005f, 20.0f), 0.3f,   timeText, parseTime);

    // ---- LFO
    addChoice (IDs::lfoShape, "LFO Shape", lfoShapeNames, 0);
    addFloat  (IDs::lfoRate,   "LFO Rate",     logRange (0.05f, 20.0f), 5.0f, hzText, parseHz);
    addFloat  (IDs::lfoPitch,  "LFO > Pitch",  NormalisableRange<float> (0.0f, 12.0f, 0.0f, 0.35f), 0.0f, semiText, parsePlain);
    addFloat  (IDs::lfoFilter, "LFO > Filter", unit, 0.0f, pctText, parsePct);
    addFloat  (IDs::lfoAmp,    "LFO > Amp",    unit, 0.0f, pctText, parsePct);

    // ---- Effects
    addFloat (IDs::chorusMix,     "Chorus Mix",     unit, 0.0f, pctText, parsePct);
    addFloat (IDs::delayMix,      "Delay Mix",      unit, 0.0f, pctText, parsePct);
    addFloat (IDs::delayTime,     "Delay Time",     logRange (0.01f, 2.0f), 0.375f, timeText, parseTime);
    addFloat (IDs::delayFeedback, "Delay Feedback", NormalisableRange<float> (0.0f, 0.95f), 0.35f, pctText, parsePct);
    addFloat (IDs::reverbMix,     "Reverb Mix",     unit, 0.0f, pctText, parsePct);
    addFloat (IDs::reverbSize,    "Reverb Size",    unit, 0.5f, pctText, parsePct);

    // ---- Master
    addFloat (IDs::velocity, "Velocity Sensitivity", unit, 0.7f, pctText, parsePct);
    addFloat (IDs::gain, "Master Gain", NormalisableRange<float> (-36.0f, 6.0f), -6.0f, dbText, parsePlain);

    return layout;
}
