#include "PresetManager.h"
#include "PluginProcessor.h"

PresetManager::PresetManager (SoundMatchAudioProcessor& p) : processor (p)
{
    refreshUserPresets();
}

juce::File PresetManager::getUserPresetFolder()
{
   #if JUCE_MAC
    // Standard Audio Unit preset location: ~/Library/Audio/Presets/<Company>/<Product>
    auto folder = juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                      .getChildFile ("Library/Audio/Presets/SoundMatch Audio/SoundMatch Synth");
   #else
    auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                      .getChildFile ("SoundMatch Synth/Presets");
   #endif
    folder.createDirectory();
    return folder;
}

int PresetManager::getNumFactoryPresets() const { return (int) getFactoryPresets().size(); }
int PresetManager::getNumPresets() const        { return getNumFactoryPresets() + userFiles.size(); }

juce::String PresetManager::getPresetCategory (int index) const
{
    if (index < 0 || index >= getNumPresets())
        return {};
    return isUserPreset (index) ? juce::String ("User") : getFactoryPresets()[(size_t) index].category;
}

juce::String PresetManager::getPresetName (int index) const
{
    if (index < 0 || index >= getNumPresets())
        return {};

    if (isUserPreset (index))
        return userFiles[index - getNumFactoryPresets()].getFileNameWithoutExtension();

    return getFactoryPresets()[(size_t) index].name;
}

void PresetManager::refreshUserPresets()
{
    userFiles = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    userFiles.sort();
    ++changeCounter;
}

void PresetManager::loadPreset (int index)
{
    if (index < 0 || index >= getNumPresets())
        return;

    if (isUserPreset (index))
    {
        if (auto xml = juce::XmlDocument::parse (userFiles[index - getNumFactoryPresets()]))
            processor.loadPresetState (juce::ValueTree::fromXml (*xml));
    }
    else
    {
        processor.applyFactoryPreset (getFactoryPresets()[(size_t) index]);
    }

    currentIndex = index;
    ++changeCounter;
}

bool PresetManager::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return false;

    auto file = getUserPresetFolder().getChildFile (name + fileExtension);
    auto state = processor.createPresetState();

    if (auto xml = state.createXml(); xml == nullptr || ! xml->writeTo (file))
        return false;

    refreshUserPresets();

    for (int i = 0; i < userFiles.size(); ++i)
        if (userFiles[i] == file)
            currentIndex = getNumFactoryPresets() + i;

    ++changeCounter;
    return true;
}

bool PresetManager::deleteUserPreset (int index)
{
    if (! isUserPreset (index) || index >= getNumPresets())
        return false;

    const bool ok = userFiles[index - getNumFactoryPresets()].deleteFile();
    refreshUserPresets();
    currentIndex = 0;
    ++changeCounter;
    return ok;
}
