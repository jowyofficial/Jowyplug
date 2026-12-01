#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

class SoundMatchAudioProcessor;

struct FactoryPreset
{
    juce::String category;
    juce::String name;
    std::vector<std::pair<juce::String, float>> values; // parameter id -> real value (choice = index)
    std::vector<float> harmonics;                       // for presets using the "Matched" wave
};

const std::vector<FactoryPreset>& getFactoryPresets();

//==============================================================================
// Factory presets (built in) + user presets (XML files on disk).
// Index space: [0, numFactory) = factory, [numFactory, numFactory + numUser) = user.
class PresetManager
{
public:
    explicit PresetManager (SoundMatchAudioProcessor& processor);

    static juce::File getUserPresetFolder();
    static constexpr const char* fileExtension = ".smpreset";

    int getNumFactoryPresets() const;
    int getNumPresets() const;
    juce::String getPresetName (int index) const;     // "Category / Name"
    juce::String getPresetCategory (int index) const;
    bool isUserPreset (int index) const { return index >= getNumFactoryPresets(); }

    void loadPreset (int index);
    bool saveUserPreset (const juce::String& name);
    bool deleteUserPreset (int index);
    void refreshUserPresets();

    int getCurrentIndex() const { return currentIndex.load(); }
    void setCurrentIndexWithoutLoading (int index) { currentIndex = index; ++changeCounter; }
    int getChangeCounter() const { return changeCounter.load(); }

private:
    SoundMatchAudioProcessor& processor;
    juce::Array<juce::File> userFiles;
    std::atomic<int> currentIndex { 0 };
    std::atomic<int> changeCounter { 0 };
};
