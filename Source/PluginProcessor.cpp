#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr int numVoices = 16;
    constexpr double maxReferenceSeconds = 60.0;

    juce::String harmonicsToString (const std::vector<float>& h)
    {
        juce::StringArray parts;
        for (auto v : h)
            parts.add (juce::String (v, 5));
        return parts.joinIntoString (",");
    }

    std::vector<float> harmonicsFromString (const juce::String& s)
    {
        std::vector<float> h;
        for (auto& part : juce::StringArray::fromTokens (s, ",", ""))
            if (part.trim().isNotEmpty())
                h.push_back (part.getFloatValue());
        return h;
    }
}

//==============================================================================
SoundMatchAudioProcessor::SoundMatchAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout()),
      params (apvts)
{
    formatManager.registerBasicFormats();

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new SynthVoice (params, waveBank));
    synth.addSound (new SynthSound());
    synth.setNoteStealingEnabled (true);

    chorusMixParam     = apvts.getRawParameterValue (IDs::chorusMix);
    delayMixParam      = apvts.getRawParameterValue (IDs::delayMix);
    delayTimeParam     = apvts.getRawParameterValue (IDs::delayTime);
    delayFeedbackParam = apvts.getRawParameterValue (IDs::delayFeedback);
    reverbMixParam     = apvts.getRawParameterValue (IDs::reverbMix);
    reverbSizeParam    = apvts.getRawParameterValue (IDs::reverbSize);
    gainParam          = apvts.getRawParameterValue (IDs::gain);

    presetManager = std::make_unique<PresetManager> (*this);

    setStatus ("Drop an audio clip of the sound you want to recreate, select the note, then press Match.");
}

SoundMatchAudioProcessor::~SoundMatchAudioProcessor()
{
    alive->store (false);
    analysisPool.removeAllJobs (true, 10000);
}

//==============================================================================
bool SoundMatchAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SoundMatchAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    waveBank.prepare (sampleRate);
    synth.setCurrentPlaybackSampleRate (sampleRate);
    keyboardState.reset();

    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };

    chorus.prepare (spec);
    chorus.setRate (0.8f);
    chorus.setDepth (0.3f);
    chorus.setCentreDelay (8.0f);
    chorus.setFeedback (0.0f);

    delayLine.prepare (spec);
    delayLine.setMaximumDelayInSamples ((int) (sampleRate * 2.1));
    delaySamples.reset (sampleRate, 0.1);
    delaySamples.setCurrentAndTargetValue ((float) (delayTimeParam->load() * sampleRate));

    reverb.prepare (spec);

    outputGain.reset (sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainParam->load()));
}

void SoundMatchAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    buffer.clear();

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);
    synth.renderNextBlock (buffer, midi, 0, numSamples);

    // Effects work in stereo; with a mono output we only run the synth.
    if (numChannels >= 2)
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);

        // Chorus
        const float chorusMix = chorusMixParam->load();
        if (chorusMix > 0.001f)
        {
            chorus.setMix (chorusMix * 0.5f);
            chorus.process (ctx);
        }

        // Delay (ping-pong-free stereo feedback delay)
        const float delayMix = delayMixParam->load();
        const float feedback = delayFeedbackParam->load();
        delaySamples.setTargetValue ((float) (delayTimeParam->load() * getSampleRate()));

        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);
        for (int i = 0; i < numSamples; ++i)
        {
            const float d = delaySamples.getNextValue();
            delayLine.setDelay (d);
            const float dl = delayLine.popSample (0);
            const float dr = delayLine.popSample (1);
            delayLine.pushSample (0, L[i] + dl * feedback);
            delayLine.pushSample (1, R[i] + dr * feedback);
            L[i] += dl * delayMix;
            R[i] += dr * delayMix;
        }

        // Reverb
        const float reverbMix = reverbMixParam->load();
        if (reverbMix > 0.001f)
        {
            juce::dsp::Reverb::Parameters rp;
            rp.roomSize = 0.3f + 0.69f * reverbSizeParam->load();
            rp.damping = 0.45f;
            rp.width = 1.0f;
            rp.wetLevel = reverbMix * 0.6f;
            rp.dryLevel = 1.0f - reverbMix * 0.4f;
            reverb.setParameters (rp);
            reverb.process (ctx);
        }
    }

    // Master gain
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (gainParam->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = outputGain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }

    // Reference ("Play original") is mixed in after the synth's gain so it plays at its real level.
    if (referencePlaying.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (referenceLock);

        if (lock.isLocked() && reference.getNumSamples() > 0)
        {
            const auto [startSec, endSec] = getAnalysisRegion();
            const int endSample = juce::jmin (reference.getNumSamples() - 1, (int) (endSec * referenceSampleRate));
            const double step = referenceSampleRate / getSampleRate();
            double pos = referencePosition.load();
            const int refChannels = reference.getNumChannels();

            for (int i = 0; i < numSamples; ++i)
            {
                const int idx = (int) pos;
                if (idx >= endSample)
                {
                    referencePlaying = false;
                    break;
                }

                const float frac = (float) (pos - idx);
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const float* src = reference.getReadPointer (juce::jmin (ch, refChannels - 1));
                    buffer.getWritePointer (ch)[i] += src[idx] + frac * (src[idx + 1] - src[idx]);
                }
                pos += step;
            }

            referencePosition = pos;
            juce::ignoreUnused (startSec);
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* SoundMatchAudioProcessor::createEditor()
{
    return new SoundMatchAudioProcessorEditor (*this);
}

//==============================================================================
int SoundMatchAudioProcessor::getNumPrograms()          { return presetManager->getNumFactoryPresets(); }
int SoundMatchAudioProcessor::getCurrentProgram()       { return juce::jmax (0, juce::jmin (presetManager->getCurrentIndex(), getNumPrograms() - 1)); }

void SoundMatchAudioProcessor::setCurrentProgram (int index)
{
    if (index >= 0 && index < getNumPrograms() && index != presetManager->getCurrentIndex())
        presetManager->loadPreset (index);
}

const juce::String SoundMatchAudioProcessor::getProgramName (int index)
{
    const auto& presets = getFactoryPresets();
    if (index < 0 || index >= (int) presets.size())
        return {};
    return presets[(size_t) index].category + " - " + presets[(size_t) index].name;
}

//==============================================================================
juce::ValueTree SoundMatchAudioProcessor::createPresetState()
{
    auto state = apvts.copyState();
    state.setProperty ("matched", harmonicsToString (getMatchedHarmonics()), nullptr);
    state.setProperty ("matchedRoot", matchedRootNote.load(), nullptr);
    return state;
}

void SoundMatchAudioProcessor::loadPresetState (const juce::ValueTree& state)
{
    if (! state.hasType (apvts.state.getType()))
        return;

    auto copy = state.createCopy();

    if (copy.hasProperty ("matched"))
        setMatchedHarmonics (harmonicsFromString (copy["matched"].toString()));
    matchedRootNote = (int) copy.getProperty ("matchedRoot", -1);

    for (auto prop : { "matched", "matchedRoot", "referencePath", "regionStart", "regionEnd", "presetIndex" })
        copy.removeProperty (prop, nullptr);

    apvts.replaceState (copy);
}

void SoundMatchAudioProcessor::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
}

void SoundMatchAudioProcessor::applyFactoryPreset (const FactoryPreset& preset)
{
    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    for (const auto& [id, value] : preset.values)
        setParam (id, value);

    if (! preset.harmonics.empty())
    {
        setMatchedHarmonics (preset.harmonics);
        matchedRootNote = -1;
    }
}

void SoundMatchAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = createPresetState();
    state.setProperty ("presetIndex", presetManager->getCurrentIndex(), nullptr);

    const auto file = getReferenceFile();
    if (file != juce::File())
    {
        state.setProperty ("referencePath", file.getFullPathName(), nullptr);
        state.setProperty ("regionStart", regionStart.load(), nullptr);
        state.setProperty ("regionEnd", regionEnd.load(), nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SoundMatchAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid())
        return;

    const auto refPath = state["referencePath"].toString();
    const double rs = state.getProperty ("regionStart", 0.0);
    const double re = state.getProperty ("regionEnd", 0.0);
    presetManager->setCurrentIndexWithoutLoading ((int) state.getProperty ("presetIndex", 0));

    loadPresetState (state);

    if (refPath.isNotEmpty())
    {
        const juce::File f (refPath);
        juce::String error;
        if (f.existsAsFile() && loadReferenceFile (f, error))
            setAnalysisRegion (rs, re);
    }
}

//==============================================================================
void SoundMatchAudioProcessor::setMatchedHarmonics (std::vector<float> harmonics)
{
    waveBank.setMatchedHarmonics (std::move (harmonics));
}

bool SoundMatchAudioProcessor::loadReferenceFile (const juce::File& file, juce::String& error)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Could not read \"" + file.getFileName() + "\". Use WAV, AIFF, FLAC, OGG or MP3.";
        return false;
    }

    const auto maxSamples = (juce::int64) (maxReferenceSeconds * reader->sampleRate);
    const int length = (int) juce::jmin (reader->lengthInSamples, maxSamples);
    const int channels = (int) juce::jlimit (1u, 2u, reader->numChannels);

    if (length < 16)
    {
        error = "The file is empty.";
        return false;
    }

    juce::AudioBuffer<float> buffer (channels, length + 1);
    buffer.clear();
    reader->read (&buffer, 0, length, 0, true, channels > 1);

    referencePlaying = false;
    {
        const juce::SpinLock::ScopedLockType lock (referenceLock);
        reference = std::move (buffer);
        referenceSampleRate = reader->sampleRate;
        referenceFile = file;
        referencePosition = 0.0;
    }

    regionStart = 0.0;
    regionEnd = 0.0;
    ++referenceVersion;

    juce::String msg = "Loaded \"" + file.getFileName() + "\". Drag across the waveform to select one note, then press Match.";
    if (reader->lengthInSamples > maxSamples)
        msg << " (Only the first 60 s were loaded.)";
    setStatus (msg);
    return true;
}

juce::File SoundMatchAudioProcessor::getReferenceFile() const
{
    const juce::SpinLock::ScopedLockType lock (referenceLock);
    return referenceFile;
}

double SoundMatchAudioProcessor::getReferenceLengthSeconds() const
{
    const juce::SpinLock::ScopedLockType lock (referenceLock);
    return reference.getNumSamples() > 0 ? (reference.getNumSamples() - 1) / referenceSampleRate : 0.0;
}

void SoundMatchAudioProcessor::setAnalysisRegion (double startSeconds, double endSeconds)
{
    if (endSeconds < startSeconds)
        std::swap (startSeconds, endSeconds);
    regionStart = juce::jmax (0.0, startSeconds);
    regionEnd = juce::jmax (0.0, endSeconds);
}

std::pair<double, double> SoundMatchAudioProcessor::getAnalysisRegion() const
{
    double len;
    {
        // Avoid locking from the audio thread: reading the length is safe enough here
        // because the buffer is only replaced under the lock and this is a plain int read.
        len = reference.getNumSamples() > 0 ? (reference.getNumSamples() - 1) / referenceSampleRate : 0.0;
    }

    const double s = regionStart.load();
    const double e = regionEnd.load();

    if (e - s < 0.01 || len <= 0.0)
        return { 0.0, len };

    return { juce::jlimit (0.0, len, s), juce::jlimit (0.0, len, e) };
}

juce::AudioBuffer<float> SoundMatchAudioProcessor::copyRegion (double& sampleRateOut) const
{
    const juce::SpinLock::ScopedLockType lock (referenceLock);
    sampleRateOut = referenceSampleRate;

    if (reference.getNumSamples() == 0)
        return {};

    const auto [s, e] = getAnalysisRegion();
    const int start = (int) (s * referenceSampleRate);
    const int end = juce::jmin (reference.getNumSamples() - 1, (int) (e * referenceSampleRate));
    const int len = juce::jmax (0, end - start);

    juce::AudioBuffer<float> out (reference.getNumChannels(), len);
    for (int ch = 0; ch < reference.getNumChannels(); ++ch)
        out.copyFrom (ch, 0, reference, ch, start, len);
    return out;
}

AnalysisResult SoundMatchAudioProcessor::analyseRegionNow()
{
    double sr = 44100.0;
    const auto clip = copyRegion (sr);
    if (clip.getNumSamples() == 0)
    {
        AnalysisResult r;
        r.message = "Load an audio file first.";
        return r;
    }
    return SoundAnalyzer::analyse (clip, sr);
}

void SoundMatchAudioProcessor::startMatching()
{
    if (analysing.exchange (true))
        return;

    double sr = 44100.0;
    auto clip = std::make_shared<juce::AudioBuffer<float>> (copyRegion (sr));

    if (clip->getNumSamples() == 0)
    {
        setStatus ("Load an audio file first (drag it onto the waveform area).");
        analysing = false;
        return;
    }

    setStatus ("Analysing...");

    analysisPool.addJob ([this, flag = alive, clip, sr]
    {
        auto result = std::make_shared<AnalysisResult> (SoundAnalyzer::analyse (*clip, sr));

        juce::MessageManager::callAsync ([this, flag, result]
        {
            if (! flag->load())
                return;
            applyAnalysisResult (*result);
            analysing = false;
        });
    });
}

void SoundMatchAudioProcessor::applyAnalysisResult (const AnalysisResult& r)
{
    if (! r.ok)
    {
        setStatus ("Could not match: " + r.message);
        return;
    }

    // Start from a clean slate so earlier settings don't colour the result.
    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    if (r.pitched)
    {
        setMatchedHarmonics (r.harmonics);
        matchedRootNote = r.rootNote;

        setParam (IDs::osc1Wave, (float) waveMatched);
        setParam (IDs::osc1Level, 0.8f);
        setParam (IDs::osc1Fine, juce::jlimit (-50.0f, 50.0f, r.centsOffset));
        setParam (IDs::osc2Level, 0.0f);
        setParam (IDs::noiseLevel, r.noiseLevel);
    }
    else
    {
        matchedRootNote = -1;
        setParam (IDs::osc1Level, 0.0f);
        setParam (IDs::osc2Level, 0.0f);
        setParam (IDs::noiseLevel, r.noiseLevel);
    }

    setParam (IDs::osc1Unison, 1.0f);
    setParam (IDs::subLevel, 0.0f);

    setParam (IDs::filterType, (float) r.filterType);
    setParam (IDs::cutoff, r.cutoff);
    setParam (IDs::resonance, r.resonance);
    setParam (IDs::filterEnvAmt, r.filterEnvAmt);
    setParam (IDs::keytrack, r.keytrack);
    setParam (IDs::drive, 0.0f);

    setParam (IDs::fAttack, 0.001f);
    setParam (IDs::fDecay, r.filterDecay);
    setParam (IDs::fSustain, 0.0f);
    setParam (IDs::fRelease, r.release);

    setParam (IDs::attack, r.attack);
    setParam (IDs::decay, r.decay);
    setParam (IDs::sustain, r.sustain);
    setParam (IDs::release, r.release);

    setParam (IDs::lfoShape, 0.0f);
    setParam (IDs::lfoRate, r.vibratoDepthSemis > 0.0f ? r.vibratoRateHz : 5.0f);
    setParam (IDs::lfoPitch, r.vibratoDepthSemis);

    setParam (IDs::chorusMix, r.chorusMix);
    setParam (IDs::delayMix, 0.0f);
    setParam (IDs::reverbMix, 0.0f);
    setParam (IDs::velocity, 0.5f);

    presetManager->setCurrentIndexWithoutLoading (-1); // "matched, not saved"

    juce::String text = "Matched!\n" + r.summary;
    if (r.pitched)
        text << "\nPlay " << SoundAnalyzer::noteName (r.rootNote) << " to hear it at the original pitch. Save it with \"Save\".";
    setStatus (text);
}

void SoundMatchAudioProcessor::setStatus (const juce::String& text)
{
    const juce::ScopedLock sl (statusLock);
    statusText = text;
    ++statusVersion;
}

juce::String SoundMatchAudioProcessor::getStatusText() const
{
    const juce::ScopedLock sl (statusLock);
    return statusText;
}

void SoundMatchAudioProcessor::setReferencePlaying (bool shouldPlay)
{
    if (shouldPlay)
    {
        const auto [s, e] = getAnalysisRegion();
        juce::ignoreUnused (e);
        referencePosition = s * referenceSampleRate;
    }
    referencePlaying = shouldPlay;
}

double SoundMatchAudioProcessor::getReferencePlayheadSeconds() const
{
    return referencePosition.load() / referenceSampleRate;
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SoundMatchAudioProcessor();
}
