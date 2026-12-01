#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

#include "Parameters.h"
#include "PresetManager.h"
#include "SoundAnalyzer.h"
#include "SynthVoice.h"
#include "Wavetable.h"

class SoundMatchAudioProcessor : public juce::AudioProcessor
{
public:
    SoundMatchAudioProcessor();
    ~SoundMatchAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SoundMatch Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    // Factory presets are exposed as host programs (Logic shows them in its preset menu).
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    juce::AudioFormatManager formatManager;

    PresetManager& getPresetManager() { return *presetManager; }
    juce::ValueTree createPresetState();
    void loadPresetState (const juce::ValueTree& state);
    void applyFactoryPreset (const FactoryPreset& preset);

    // ---- Matched waveform
    void setMatchedHarmonics (std::vector<float> harmonics);
    std::vector<float> getMatchedHarmonics() const { return waveBank.getMatchedHarmonics(); }
    int getMatchedVersion() const { return waveBank.getVersion(); }
    int getMatchedRootNote() const { return matchedRootNote.load(); }

    // ---- Reference audio & sound matching
    bool loadReferenceFile (const juce::File& file, juce::String& error);
    juce::File getReferenceFile() const;
    int getReferenceVersion() const { return referenceVersion.load(); }
    double getReferenceLengthSeconds() const;

    void setAnalysisRegion (double startSeconds, double endSeconds); // end <= start = whole clip
    std::pair<double, double> getAnalysisRegion() const;             // resolved, in seconds

    void startMatching();                     // async; result is applied on the message thread
    AnalysisResult analyseRegionNow();        // synchronous
    void applyAnalysisResult (const AnalysisResult& result);
    bool isAnalysing() const { return analysing.load(); }
    juce::String getStatusText() const;
    int getStatusVersion() const { return statusVersion.load(); }

    void setReferencePlaying (bool shouldPlay);
    bool isReferencePlaying() const { return referencePlaying.load(); }
    double getReferencePlayheadSeconds() const;

private:
    void setStatus (const juce::String& text);
    void setParam (const juce::String& id, float realValue);
    juce::AudioBuffer<float> copyRegion (double& sampleRateOut) const;

    WaveBank waveBank;
    SynthParams params;
    juce::Synthesiser synth;
    std::unique_ptr<PresetManager> presetManager;

    // Effects
    juce::dsp::Chorus<float> chorus;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine { 192000 * 2 + 16 };
    juce::SmoothedValue<float> delaySamples;
    juce::dsp::Reverb reverb;
    juce::SmoothedValue<float> outputGain;

    std::atomic<float>* chorusMixParam;
    std::atomic<float>* delayMixParam;
    std::atomic<float>* delayTimeParam;
    std::atomic<float>* delayFeedbackParam;
    std::atomic<float>* reverbMixParam;
    std::atomic<float>* reverbSizeParam;
    std::atomic<float>* gainParam;

    // Reference audio (guarded by referenceLock; the audio thread only try-locks)
    mutable juce::SpinLock referenceLock;
    juce::AudioBuffer<float> reference;
    double referenceSampleRate = 44100.0;
    juce::File referenceFile;
    std::atomic<int> referenceVersion { 0 };
    std::atomic<double> regionStart { 0.0 }, regionEnd { 0.0 };
    std::atomic<bool> referencePlaying { false };
    std::atomic<double> referencePosition { 0.0 }; // in reference samples

    std::atomic<int> matchedRootNote { -1 };

    // Analysis
    juce::ThreadPool analysisPool { 1 };
    std::atomic<bool> analysing { false };
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    juce::CriticalSection statusLock;
    juce::String statusText;
    std::atomic<int> statusVersion { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoundMatchAudioProcessor)
};
