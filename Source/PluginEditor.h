#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

//==============================================================================
class SynthLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SynthLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override;

    static const juce::Colour background, panel, panelEdge, accent, accent2, text, textDim;
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& labelText);
    void resized() override;

private:
    juce::Label label;
    juce::Slider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class Choice : public juce::Component
{
public:
    Choice (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
            const juce::String& labelText, const juce::StringArray& items);
    void resized() override;

private:
    juce::Label label;
    juce::ComboBox box;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

//==============================================================================
// Waveform of the reference clip. Drag to select the note to analyse, drop files onto it.
class WaveformView : public juce::Component,
                     public juce::FileDragAndDropTarget,
                     private juce::ChangeListener
{
public:
    explicit WaveformView (SoundMatchAudioProcessor& p);
    ~WaveformView() override;

    void setFile (const juce::File& file);
    void paint (juce::Graphics&) override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

    std::function<void (const juce::File&)> onFileDropped;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    double xToSeconds (float x) const;
    float secondsToX (double s) const;

    SoundMatchAudioProcessor& processor;
    juce::AudioThumbnailCache cache { 4 };
    juce::AudioThumbnail thumbnail;
    bool hasFile = false, dragOver = false;
    double dragStart = 0.0;
};

//==============================================================================
// Bar display of the matched waveform's harmonics.
class HarmonicView : public juce::Component
{
public:
    void setHarmonics (std::vector<float> h) { harmonics = std::move (h); repaint(); }
    void paint (juce::Graphics&) override;

private:
    std::vector<float> harmonics;
};

//==============================================================================
class SoundMatchAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit SoundMatchAudioProcessorEditor (SoundMatchAudioProcessor&);
    ~SoundMatchAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Section
    {
        explicit Section (juce::String t) : title (std::move (t)) {}
        juce::String title;
        std::vector<juce::Component*> items;
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    void addKnob (Section& s, const juce::String& id, const juce::String& name);
    void addChoice (Section& s, const juce::String& id, const juce::String& name, const juce::StringArray& items);
    void layoutRow (std::vector<Section*> row, juce::Rectangle<int> area);

    void refreshPresetList();
    void loadAudioFile (const juce::File& file);
    void openFileChooser();
    void savePresetDialog();

    SoundMatchAudioProcessor& processor;
    SynthLookAndFeel lnf;

    std::vector<std::unique_ptr<juce::Component>> controls;
    Section osc1 { "OSC 1" }, osc2 { "OSC 2" }, mix { "MIX" };
    Section filter { "FILTER" }, filterEnv { "FILTER ENV" }, ampEnv { "AMP ENV" };
    Section lfo { "LFO" }, fx { "EFFECTS" }, master { "MASTER" };
    juce::Rectangle<int> matchArea;

    // Header / presets
    juce::Label title;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, deleteButton { "Delete" };
    int lastPresetCounter = -1;

    // Sound match
    WaveformView waveform;
    HarmonicView harmonicView;
    juce::TextButton loadButton { "Load audio..." }, playButton { "Play original" }, matchButton { "MATCH SOUND" };
    juce::Label statusLabel, matchTitle, harmonicsTitle;
    int lastStatusVersion = -1, lastReferenceVersion = -1, lastMatchedVersion = -1;
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoundMatchAudioProcessorEditor)
};
