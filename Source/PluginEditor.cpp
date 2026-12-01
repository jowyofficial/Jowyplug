#include "PluginEditor.h"

//==============================================================================
const juce::Colour SynthLookAndFeel::background { 0xff15171c };
const juce::Colour SynthLookAndFeel::panel      { 0xff1e2128 };
const juce::Colour SynthLookAndFeel::panelEdge  { 0xff2c313b };
const juce::Colour SynthLookAndFeel::accent     { 0xff4fd1c5 };
const juce::Colour SynthLookAndFeel::accent2    { 0xfff6ad55 };
const juce::Colour SynthLookAndFeel::text       { 0xffe2e8f0 };
const juce::Colour SynthLookAndFeel::textDim    { 0xff8a94a6 };

SynthLookAndFeel::SynthLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, background);
    setColour (juce::ComboBox::outlineColourId, panelEdge);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, accent);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::TextButton::buttonColourId, panelEdge);
    setColour (juce::TextButton::buttonOnColourId, accent2);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, background);
    setColour (juce::TextEditor::backgroundColourId, background);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, panelEdge);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, panelEdge);
}

void SynthLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = 3.0f;
    const float arcRadius = radius - lineW;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (panelEdge);
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Bipolar parameters draw their arc from the centre (0).
    float fromAngle = startAngle;
    if (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0)
        fromAngle = startAngle + (float) slider.valueToProportionOfLength (0.0) * (endAngle - startAngle);

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                         juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
    g.setColour (slider.isEnabled() ? accent : textDim);
    g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float knobR = arcRadius - 5.0f;
    g.setColour (panelEdge.brighter (0.15f));
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -knobR + 2.0f, 3.0f, knobR * 0.55f, 1.5f);
    g.setColour (text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& labelText)
    : attachment (state, paramID, slider)
{
    label.setText (labelText, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (12.0f));
    label.setColour (juce::Label::textColourId, SynthLookAndFeel::textDim);
    addAndMakeVisible (label);

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    if (auto* p = state.getParameter (paramID))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);

    // The attachment was created before the slider was configured; refresh the text box.
    slider.updateText();
}

void Knob::resized()
{
    auto b = getLocalBounds();
    label.setBounds (b.removeFromTop (14));
    slider.setBounds (b);
}

Choice::Choice (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
                const juce::String& labelText, const juce::StringArray& items)
{
    label.setText (labelText, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (12.0f));
    label.setColour (juce::Label::textColourId, SynthLookAndFeel::textDim);
    addAndMakeVisible (label);

    box.addItemList (items, 1);
    box.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (box);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramID, box);
}

void Choice::resized()
{
    auto b = getLocalBounds();
    label.setBounds (b.removeFromTop (14));
    box.setBounds (b.withSizeKeepingCentre (b.getWidth() - 4, 24));
}

//==============================================================================
WaveformView::WaveformView (SoundMatchAudioProcessor& p)
    : processor (p), thumbnail (256, p.formatManager, cache)
{
    thumbnail.addChangeListener (this);
}

WaveformView::~WaveformView()
{
    thumbnail.removeChangeListener (this);
}

void WaveformView::setFile (const juce::File& file)
{
    hasFile = file.existsAsFile();
    if (hasFile)
        thumbnail.setSource (new juce::FileInputSource (file));
    else
        thumbnail.clear();
    repaint();
}

double WaveformView::xToSeconds (float x) const
{
    const double len = processor.getReferenceLengthSeconds();
    return juce::jlimit (0.0, len, (double) x / juce::jmax (1, getWidth()) * len);
}

float WaveformView::secondsToX (double s) const
{
    const double len = processor.getReferenceLengthSeconds();
    return len > 0.0 ? (float) (s / len * getWidth()) : 0.0f;
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (SynthLookAndFeel::background);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (dragOver ? SynthLookAndFeel::accent : SynthLookAndFeel::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, dragOver ? 2.0f : 1.0f);

    if (! hasFile || thumbnail.getTotalLength() <= 0.0)
    {
        g.setColour (SynthLookAndFeel::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText ("Drop an audio clip here (WAV, AIFF, MP3, FLAC)\n"
                          "Tip: use a clip where the sound plays alone - solo it, or use a separated stem.",
                          getLocalBounds().reduced (12), juce::Justification::centred, 3);
        return;
    }

    const auto [s, e] = processor.getAnalysisRegion();
    const double len = processor.getReferenceLengthSeconds();
    const bool hasSelection = (e - s) < len - 0.001;

    // Selection
    if (hasSelection)
    {
        g.setColour (SynthLookAndFeel::accent.withAlpha (0.15f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (secondsToX (s), 0.0f, secondsToX (e), b.getBottom()));
    }

    g.setColour (SynthLookAndFeel::accent.withAlpha (0.85f));
    thumbnail.drawChannels (g, getLocalBounds().reduced (2, 6), 0.0, thumbnail.getTotalLength(), 1.0f);

    if (hasSelection)
    {
        g.setColour (SynthLookAndFeel::accent2);
        g.drawVerticalLine ((int) secondsToX (s), 0.0f, b.getBottom());
        g.drawVerticalLine ((int) secondsToX (e), 0.0f, b.getBottom());
    }

    if (processor.isReferencePlaying())
    {
        g.setColour (juce::Colours::white);
        g.drawVerticalLine ((int) secondsToX (processor.getReferencePlayheadSeconds()), 0.0f, b.getBottom());
    }

    g.setColour (SynthLookAndFeel::textDim);
    g.setFont (juce::FontOptions (11.0f));
    const juce::String info = hasSelection
        ? "Selection: " + juce::String (s, 2) + " - " + juce::String (e, 2) + " s   (click to clear)"
        : "Whole clip (" + juce::String (len, 2) + " s) - drag to select one note";
    g.drawText (info, getLocalBounds().reduced (8, 4), juce::Justification::topLeft);
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    dragStart = xToSeconds ((float) e.x);
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    processor.setAnalysisRegion (dragStart, xToSeconds ((float) e.x));
    repaint();
}

void WaveformView::mouseUp (const juce::MouseEvent& e)
{
    if (std::abs (xToSeconds ((float) e.x) - dragStart) < 0.01)
        processor.setAnalysisRegion (0.0, 0.0);
    repaint();
}

bool WaveformView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;aifc;mp3;flac;ogg;m4a;caf"))
            return true;
    return false;
}

void WaveformView::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    if (! files.isEmpty() && onFileDropped)
        onFileDropped (juce::File (files[0]));
    repaint();
}

//==============================================================================
void HarmonicView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (SynthLookAndFeel::background);
    g.fillRoundedRectangle (b, 4.0f);

    if (harmonics.empty())
        return;

    const int n = juce::jmin (64, (int) harmonics.size());
    const float w = (b.getWidth() - 4.0f) / (float) juce::jmax (n, 16);

    for (int i = 0; i < n; ++i)
    {
        // dB scale, -60 dB .. 0 dB
        const float a = harmonics[(size_t) i];
        const float db = a > 0.0f ? juce::jmax (-60.0f, 20.0f * std::log10 (a)) : -60.0f;
        const float h = (db + 60.0f) / 60.0f * (b.getHeight() - 4.0f);
        g.setColour (i == 0 ? SynthLookAndFeel::accent2 : SynthLookAndFeel::accent);
        g.fillRect (juce::Rectangle<float> (2.0f + i * w + 1.0f, b.getBottom() - 2.0f - h, juce::jmax (1.0f, w - 2.0f), h));
    }
}

//==============================================================================
SoundMatchAudioProcessorEditor::SoundMatchAudioProcessorEditor (SoundMatchAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), waveform (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);

    // ---- Controls
    addChoice (osc1, IDs::osc1Wave, "Wave", waveNames);
    addKnob (osc1, IDs::osc1Octave, "Octave");
    addKnob (osc1, IDs::osc1Semi, "Semi");
    addKnob (osc1, IDs::osc1Fine, "Fine");
    addKnob (osc1, IDs::osc1Level, "Level");
    addKnob (osc1, IDs::osc1Unison, "Unison");
    addKnob (osc1, IDs::osc1Detune, "Detune");

    addChoice (osc2, IDs::osc2Wave, "Wave", waveNames);
    addKnob (osc2, IDs::osc2Octave, "Octave");
    addKnob (osc2, IDs::osc2Semi, "Semi");
    addKnob (osc2, IDs::osc2Fine, "Fine");
    addKnob (osc2, IDs::osc2Level, "Level");
    addKnob (osc2, IDs::osc2Unison, "Unison");
    addKnob (osc2, IDs::osc2Detune, "Detune");

    addKnob (mix, IDs::subLevel, "Sub");
    addKnob (mix, IDs::noiseLevel, "Noise");

    addChoice (filter, IDs::filterType, "Type", filterTypeNames);
    addKnob (filter, IDs::cutoff, "Cutoff");
    addKnob (filter, IDs::resonance, "Reso");
    addKnob (filter, IDs::filterEnvAmt, "Env Amt");
    addKnob (filter, IDs::keytrack, "Key Trk");
    addKnob (filter, IDs::drive, "Drive");

    addKnob (filterEnv, IDs::fAttack, "Attack");
    addKnob (filterEnv, IDs::fDecay, "Decay");
    addKnob (filterEnv, IDs::fSustain, "Sustain");
    addKnob (filterEnv, IDs::fRelease, "Release");

    addKnob (ampEnv, IDs::attack, "Attack");
    addKnob (ampEnv, IDs::decay, "Decay");
    addKnob (ampEnv, IDs::sustain, "Sustain");
    addKnob (ampEnv, IDs::release, "Release");

    addChoice (lfo, IDs::lfoShape, "Shape", lfoShapeNames);
    addKnob (lfo, IDs::lfoRate, "Rate");
    addKnob (lfo, IDs::lfoPitch, "> Pitch");
    addKnob (lfo, IDs::lfoFilter, "> Filter");
    addKnob (lfo, IDs::lfoAmp, "> Amp");

    addKnob (fx, IDs::chorusMix, "Chorus");
    addKnob (fx, IDs::delayMix, "Delay");
    addKnob (fx, IDs::delayTime, "Time");
    addKnob (fx, IDs::delayFeedback, "Feedback");
    addKnob (fx, IDs::reverbMix, "Reverb");
    addKnob (fx, IDs::reverbSize, "Size");

    addKnob (master, IDs::velocity, "Velocity");
    addKnob (master, IDs::gain, "Gain");

    // ---- Header
    title.setText ("SOUNDMATCH SYNTH", juce::dontSendNotification);
    title.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, SynthLookAndFeel::accent);
    addAndMakeVisible (title);

    presetBox.setTextWhenNothingSelected ("Choose preset...");
    presetBox.onChange = [this]
    {
        const int index = presetBox.getSelectedId() - 1;
        if (index >= 0 && index != processor.getPresetManager().getCurrentIndex())
            processor.getPresetManager().loadPreset (index);
    };
    addAndMakeVisible (presetBox);

    prevButton.onClick = [this]
    {
        auto& pm = processor.getPresetManager();
        const int current = juce::jmax (0, pm.getCurrentIndex());
        pm.loadPreset ((current - 1 + pm.getNumPresets()) % pm.getNumPresets());
    };
    nextButton.onClick = [this]
    {
        auto& pm = processor.getPresetManager();
        pm.loadPreset ((pm.getCurrentIndex() + 1) % pm.getNumPresets());
    };
    saveButton.onClick = [this] { savePresetDialog(); };
    deleteButton.onClick = [this]
    {
        auto& pm = processor.getPresetManager();
        if (pm.getCurrentIndex() >= 0 && pm.isUserPreset (pm.getCurrentIndex()))
            pm.deleteUserPreset (pm.getCurrentIndex());
    };

    for (auto* b : { &prevButton, &nextButton, &saveButton, &deleteButton })
        addAndMakeVisible (b);

    // ---- Sound match
    matchTitle.setText ("SOUND MATCH  -  recreate a sound from a song", juce::dontSendNotification);
    matchTitle.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    matchTitle.setColour (juce::Label::textColourId, SynthLookAndFeel::accent2);
    addAndMakeVisible (matchTitle);

    waveform.onFileDropped = [this] (const juce::File& f) { loadAudioFile (f); };
    addAndMakeVisible (waveform);

    loadButton.onClick = [this] { openFileChooser(); };
    playButton.setClickingTogglesState (false);
    playButton.onClick = [this] { processor.setReferencePlaying (! processor.isReferencePlaying()); };
    matchButton.setColour (juce::TextButton::buttonColourId, SynthLookAndFeel::accent.darker (0.3f));
    matchButton.onClick = [this] { processor.startMatching(); };
    for (auto* b : { &loadButton, &playButton, &matchButton })
        addAndMakeVisible (b);

    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setFont (juce::FontOptions (12.5f));
    statusLabel.setColour (juce::Label::backgroundColourId, SynthLookAndFeel::background);
    statusLabel.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (statusLabel);

    harmonicsTitle.setText ("Matched waveform (harmonics)", juce::dontSendNotification);
    harmonicsTitle.setFont (juce::FontOptions (11.0f));
    harmonicsTitle.setColour (juce::Label::textColourId, SynthLookAndFeel::textDim);
    addAndMakeVisible (harmonicsTitle);
    addAndMakeVisible (harmonicView);

    // ---- Keyboard
    keyboard.setLowestVisibleKey (36);
    keyboard.setKeyWidth (18.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, SynthLookAndFeel::accent.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, SynthLookAndFeel::accent.withAlpha (0.25f));
    addAndMakeVisible (keyboard);

    setSize (1240, 730);
    timerCallback();
    startTimerHz (30);
}

SoundMatchAudioProcessorEditor::~SoundMatchAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SoundMatchAudioProcessorEditor::addKnob (Section& s, const juce::String& id, const juce::String& name)
{
    auto k = std::make_unique<Knob> (processor.apvts, id, name);
    addAndMakeVisible (*k);
    s.items.push_back (k.get());
    controls.push_back (std::move (k));
}

void SoundMatchAudioProcessorEditor::addChoice (Section& s, const juce::String& id, const juce::String& name,
                                                const juce::StringArray& items)
{
    auto c = std::make_unique<Choice> (processor.apvts, id, name, items);
    addAndMakeVisible (*c);
    s.items.push_back (c.get());
    controls.push_back (std::move (c));
}

//==============================================================================
void SoundMatchAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (SynthLookAndFeel::background);

    auto drawPanel = [&g] (juce::Rectangle<int> r, const juce::String& t)
    {
        g.setColour (SynthLookAndFeel::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (SynthLookAndFeel::panelEdge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
        if (t.isNotEmpty())
        {
            g.setColour (SynthLookAndFeel::textDim);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (t, r.reduced (10, 4).removeFromTop (14), juce::Justification::left);
        }
    };

    for (auto* s : { &osc1, &osc2, &mix, &filter, &filterEnv, &ampEnv, &lfo, &fx, &master })
        drawPanel (s->bounds, s->title);

    drawPanel (matchArea, {});
}

void SoundMatchAudioProcessorEditor::layoutRow (std::vector<Section*> row, juce::Rectangle<int> area)
{
    constexpr int gap = 8, pad = 6;
    auto weightOf = [] (juce::Component* c) { return dynamic_cast<Choice*> (c) != nullptr ? 1.5f : 1.0f; };

    float cells = 0.0f;
    for (auto* s : row)
        for (auto* item : s->items)
            cells += weightOf (item);

    const int available = area.getWidth() - gap * ((int) row.size() - 1) - pad * 2 * (int) row.size();
    const float cellW = (float) available / cells;

    float x = (float) area.getX();
    for (auto* s : row)
    {
        float sectionCells = 0.0f;
        for (auto* item : s->items)
            sectionCells += weightOf (item);

        const int w = (int) std::round (cellW * sectionCells) + pad * 2;
        s->bounds = juce::Rectangle<int> ((int) x, area.getY(), w, area.getHeight());
        x += (float) (w + gap);

        auto inner = s->bounds.reduced (pad, 4);
        inner.removeFromTop (16);
        float cx = (float) inner.getX();
        for (auto* item : s->items)
        {
            const float iw = cellW * weightOf (item);
            item->setBounds ((int) cx, inner.getY(), (int) iw, inner.getHeight());
            cx += iw;
        }
    }
}

void SoundMatchAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);

    // Header
    auto header = area.removeFromTop (34);
    title.setBounds (header.removeFromLeft (240));
    deleteButton.setBounds (header.removeFromRight (70).reduced (2));
    saveButton.setBounds (header.removeFromRight (70).reduced (2));
    nextButton.setBounds (header.removeFromRight (34).reduced (2));
    auto presetArea = header.removeFromRight (360);
    prevButton.setBounds (presetArea.removeFromLeft (34).reduced (2));
    presetBox.setBounds (presetArea.reduced (2));
    area.removeFromTop (6);

    // Synth rows
    const int rowH = 112;
    layoutRow ({ &osc1, &osc2, &mix }, area.removeFromTop (rowH));
    area.removeFromTop (8);
    layoutRow ({ &filter, &filterEnv, &ampEnv }, area.removeFromTop (rowH));
    area.removeFromTop (8);
    layoutRow ({ &lfo, &fx, &master }, area.removeFromTop (rowH));
    area.removeFromTop (8);

    // Keyboard at the bottom
    keyboard.setBounds (area.removeFromBottom (78));
    area.removeFromBottom (8);

    // Sound match panel
    matchArea = area;
    auto m = area.reduced (10, 6);
    matchTitle.setBounds (m.removeFromTop (18));
    m.removeFromTop (4);

    auto right = m.removeFromRight (400);
    m.removeFromRight (10);
    auto buttons = m.removeFromRight (150);
    m.removeFromRight (10);
    waveform.setBounds (m);

    const int bh = (buttons.getHeight() - 16) / 3;
    loadButton.setBounds (buttons.removeFromTop (bh));
    buttons.removeFromTop (8);
    playButton.setBounds (buttons.removeFromTop (bh));
    buttons.removeFromTop (8);
    matchButton.setBounds (buttons);

    auto harm = right.removeFromBottom (54);
    harmonicsTitle.setBounds (harm.removeFromTop (14));
    harmonicView.setBounds (harm);
    right.removeFromBottom (4);
    statusLabel.setBounds (right);
}

//==============================================================================
void SoundMatchAudioProcessorEditor::refreshPresetList()
{
    auto& pm = processor.getPresetManager();
    presetBox.clear (juce::dontSendNotification);

    juce::String lastCategory;
    for (int i = 0; i < pm.getNumPresets(); ++i)
    {
        const auto category = pm.getPresetCategory (i);
        if (category != lastCategory)
        {
            presetBox.addSectionHeading (category);
            lastCategory = category;
        }
        presetBox.addItem (pm.getPresetName (i), i + 1);
    }

    if (pm.getCurrentIndex() < 0)
    {
        presetBox.setSelectedId (0, juce::dontSendNotification);
        presetBox.setText ("Matched sound (not saved yet)", juce::dontSendNotification);
    }
    else
    {
        presetBox.setSelectedId (pm.getCurrentIndex() + 1, juce::dontSendNotification);
    }
    deleteButton.setEnabled (pm.getCurrentIndex() >= 0 && pm.isUserPreset (pm.getCurrentIndex()));
}

void SoundMatchAudioProcessorEditor::timerCallback()
{
    if (const int c = processor.getPresetManager().getChangeCounter(); c != lastPresetCounter)
    {
        lastPresetCounter = c;
        refreshPresetList();
    }

    if (const int v = processor.getStatusVersion(); v != lastStatusVersion)
    {
        lastStatusVersion = v;
        statusLabel.setText (processor.getStatusText(), juce::dontSendNotification);
    }

    if (const int v = processor.getReferenceVersion(); v != lastReferenceVersion)
    {
        lastReferenceVersion = v;
        waveform.setFile (processor.getReferenceFile());
    }

    if (const int v = processor.getMatchedVersion(); v != lastMatchedVersion)
    {
        lastMatchedVersion = v;
        harmonicView.setHarmonics (processor.getMatchedHarmonics());
    }

    const bool playing = processor.isReferencePlaying();
    playButton.setButtonText (playing ? "Stop original" : "Play original");
    playButton.setToggleState (playing, juce::dontSendNotification);

    const bool busy = processor.isAnalysing();
    matchButton.setEnabled (! busy);
    matchButton.setButtonText (busy ? "Analysing..." : "MATCH SOUND");

    if (playing)
        waveform.repaint();
}

void SoundMatchAudioProcessorEditor::loadAudioFile (const juce::File& file)
{
    juce::String error;
    if (! processor.loadReferenceFile (file, error))
        statusLabel.setText (error, juce::dontSendNotification);
}

void SoundMatchAudioProcessorEditor::openFileChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Choose an audio clip to match",
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.aifc;*.mp3;*.flac;*.ogg;*.m4a;*.caf");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile())
                                      loadAudioFile (f);
                              });
}

void SoundMatchAudioProcessorEditor::savePresetDialog()
{
    auto& pm = processor.getPresetManager();
    const auto suggested = (pm.getCurrentIndex() >= 0 && pm.isUserPreset (pm.getCurrentIndex())) ? pm.getPresetName (pm.getCurrentIndex())
                                                                   : juce::String ("My Sound");

    auto* window = new juce::AlertWindow ("Save preset", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", suggested);
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<SoundMatchAudioProcessorEditor> safeThis (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window] (int result)
    {
        if (result == 1 && safeThis != nullptr)
        {
            const auto name = window->getTextEditorContents ("name");
            if (! safeThis->processor.getPresetManager().saveUserPreset (name))
                safeThis->statusLabel.setText ("Could not save the preset.", juce::dontSendNotification);
        }
    }), true);
}
