#include "PluginEditor.h"

namespace vf
{
EffectLibrary::EffectLibrary() { open.fill (false); open[0] = true; open[1] = true; }

std::vector<EffectLibrary::Row> EffectLibrary::rows() const
{
    std::vector<Row> result;
    for (int c = 0; c < (int) categories.size(); ++c)
    {
        result.push_back ({ c, nullptr });
        if (open[(size_t) c])
            for (const auto& e : effects)
                if (juce::String (e.category) == categories[(size_t) c])
                    result.push_back ({ c, &e });
    }
    return result;
}

int EffectLibrary::getContentHeight() const
{
    int h = 0;
    for (const auto& r : rows()) h += r.effect == nullptr ? headerHeight : effectHeight;
    return h + 8;
}

void EffectLibrary::updateHeight() { setSize (getWidth(), getContentHeight()); repaint(); }

const EffectLibrary::Row* EffectLibrary::rowAt (int y, std::vector<Row>& all) const
{
    int top = 0;
    for (const auto& r : all)
    {
        top += r.effect == nullptr ? headerHeight : effectHeight;
        if (y < top) return &r;
    }
    return nullptr;
}

void EffectLibrary::paint (juce::Graphics& g)
{
    int y = 0;
    for (const auto& r : rows())
    {
        if (r.effect == nullptr)
        {
            juce::Path chevron;
            chevron.addTriangle (-4.0f, -3.0f, 4.0f, -3.0f, 0.0f, 3.0f);
            g.setColour (theme::muted);
            g.fillPath (chevron, juce::AffineTransform::rotation (open[(size_t) r.category] ? 0.0f : -juce::MathConstants<float>::halfPi)
                                     .translated (16.0f, y + headerHeight * 0.5f));
            g.setColour (theme::text);
            g.setFont (theme::font (15.0f, true));
            g.drawText (categories[(size_t) r.category], 28, y, getWidth() - 30, headerHeight, juce::Justification::centredLeft);
            y += headerHeight;
        }
        else
        {
            g.setColour (juce::Colour (r.effect->colour).withAlpha (0.55f));
            g.fillEllipse (29.0f, y + 9.0f, 8.0f, 8.0f);
            g.setColour (theme::muted);
            g.setFont (theme::font (14.0f));
            g.drawText (r.effect->name, 46, y, getWidth() - 50, effectHeight, juce::Justification::centredLeft);
            y += effectHeight;
        }
    }
}

void EffectLibrary::mouseUp (const juce::MouseEvent& e)
{
    auto all = rows();
    if (auto* r = rowAt (e.y, all); r != nullptr && r->effect == nullptr)
    {
        open[(size_t) r->category] = ! open[(size_t) r->category];
        updateHeight();
    }
}

juce::String EffectLibrary::getTooltip()
{
    auto all = rows();
    const auto* r = rowAt (getMouseXYRelative().y, all);
    if (r == nullptr || r->effect == nullptr) return {};
    return juce::String (r->effect->description) + ". Arrives in phase " + juce::String (r->effect->phase) + ".";
}

VoxFrescoEditor::VoxFrescoEditor (VoxFrescoProcessor& p)
    : AudioProcessorEditor (p), processor (p),
      outputAttachment (p.parameters, "output", output), waveform (p)
{
    setLookAndFeel (&look);
    tooltips.setLookAndFeel (&look);

    for (auto* b : { &loadButton, &captureButton, &playButton, &removeButton, &zoomOut, &zoomIn, &fitButton, &followButton })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
    }
    loadButton.onClick    = [this] { chooseFile(); };
    captureButton.onClick = [this] { toggleCapture(); };
    playButton.onClick    = [this] { togglePlay(); };
    removeButton.onClick  = [this] { processor.clearClip(); };
    zoomOut.onClick       = [this] { waveform.zoomBy (2.0); };
    zoomIn.onClick        = [this] { waveform.zoomBy (0.5); };
    fitButton.onClick     = [this] { waveform.fit(); };
    followButton.setClickingTogglesState (true);
    followButton.onClick  = [this] { waveform.followPlayhead = followButton.getToggleState(); };

    captureButton.setTooltip ("Record the track this plugin is on, up to 5 minutes");
    removeButton.setTooltip ("Remove the audio from the plugin. Files on disk are not touched.");
    zoomOut.setTooltip ("Zoom out (- key)");
    zoomIn.setTooltip ("Zoom in (+ key)");
    fitButton.setTooltip ("Show the whole take (F)");
    followButton.setTooltip ("Scroll with the playhead");

    bpmLabel.setTooltip ("Follows the DAW. Double-click to type a tempo when no DAW tempo is available.");
    bpmLabel.onTextChange = [this]
    {
        const double v = bpmLabel.getText().getDoubleValue();
        if (v >= 20.0 && v <= 400.0) processor.bpm = v;
        timerCallback();
    };
    for (auto* l : { &bpmLabel, &sigLabel, &cpuLabel, &outputLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (theme::font (15.0f));
        addAndMakeVisible (l);
    }
    cpuLabel.setColour (juce::Label::textColourId, theme::muted);
    outputLabel.setColour (juce::Label::textColourId, theme::muted);
    outputLabel.setText ("Output", juce::dontSendNotification);

    output.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    output.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
    output.setTextValueSuffix (" dB");
    output.setDoubleClickReturnValue (true, 0.0);
    output.setTitle ("Output level");
    addAndMakeVisible (output);

    addAndMakeVisible (waveform);
    libraryViewport.setViewedComponent (&library, false);
    libraryViewport.setScrollBarsShown (true, false);
    libraryViewport.setScrollBarThickness (6);
    addAndMakeVisible (libraryViewport);

    setWantsKeyboardFocus (true);
    const int savedWidth = processor.editorWidth, savedHeight = processor.editorHeight;   // resized() overwrites them
    setResizable (true, true);
    setResizeLimits (1000, 620, 2400, 1500);
    setSize (savedWidth, savedHeight);
    timerCallback();
    startTimerHz (30);
}

VoxFrescoEditor::~VoxFrescoEditor()
{
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void VoxFrescoEditor::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a vocal", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile())
                                  processor.loadFileAsync (fc.getResult());
                          });
}

void VoxFrescoEditor::togglePlay()
{
    auto& engine = processor.engine;
    if (engine.isPlaying()) engine.stop();
    else if (! processor.hostIsPlaying && engine.getClip() != nullptr) { engine.play(); waveform.followPlayhead = true; }
    timerCallback();
}

void VoxFrescoEditor::toggleCapture()
{
    if (processor.engine.getCaptureState() == AudioEngine::CaptureState::idle) processor.startCapture();
    else processor.stopCapture();
    timerCallback();
}

juce::String VoxFrescoEditor::clipSummary() const
{
    if (processor.lastError.isNotEmpty()) return processor.lastError;
    const auto clip = processor.engine.getClip();
    if (clip == nullptr) return "No audio loaded";

    const float peak = juce::Decibels::gainToDecibels (clip->getPeakLevel(), -100.0f);
    return clip->getName() + "    " + juce::String (clip->getLengthSeconds(), 2) + " s    "
         + juce::String (clip->getSampleRate() / 1000.0, 1) + " kHz    "
         + (clip->getAudio().getNumChannels() == 1 ? "mono" : "stereo") + "    peak "
         + juce::String (peak, 1) + " dBFS    starts at "
         + juce::String (clip->getTimelineStart(), 2) + " s on the timeline";
}

void VoxFrescoEditor::timerCallback()
{
    const auto state = processor.engine.getCaptureState();
    const bool capturing = state != AudioEngine::CaptureState::idle;
    const bool hasClip = processor.engine.getClip() != nullptr;

    captureButton.setButtonText (capturing ? "Stop capture" : "Capture");
    captureButton.setColour (juce::TextButton::buttonColourId, capturing ? theme::red.darker (0.4f) : theme::raised);
    playButton.setButtonText (processor.engine.isPlaying() ? "Stop" : "Play");
    playButton.setEnabled (hasClip && ! capturing && ! processor.hostIsPlaying);
    playButton.setTooltip (processor.hostIsPlaying ? "The DAW is playing. Stop it to preview here."
                                                   : "Preview from the playhead (space bar)");
    removeButton.setEnabled (hasClip && ! capturing);
    loadButton.setEnabled (! capturing);
    followButton.setToggleState (waveform.followPlayhead, juce::dontSendNotification);

    const bool fromHost = processor.hostProvidesTempo;
    bpmLabel.setEditable (false, ! fromHost, false);
    if (! bpmLabel.isBeingEdited())
        bpmLabel.setText (juce::String (processor.bpm.load(), 1) + " BPM", juce::dontSendNotification);
    sigLabel.setText (juce::String (processor.timeSigTop.load()) + "/" + juce::String (processor.timeSigBottom.load()),
                      juce::dontSendNotification);
    if (ticks++ % 8 == 0)
        cpuLabel.setText ("CPU " + juce::String (processor.load.getLoadAsPercentage(), 1) + "%", juce::dontSendNotification);

    waveform.update();

    if (const auto summary = clipSummary(); summary != lastSummary)
    {
        lastSummary = summary;
        repaint (infoArea);
    }
}

bool VoxFrescoEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)  { if (playButton.isEnabled()) togglePlay(); return true; }
    if (key == juce::KeyPress::homeKey)   { processor.engine.seek (0.0); return true; }
    const auto c = key.getTextCharacter();
    if (c == '+' || c == '=') { waveform.zoomBy (0.5); return true; }
    if (c == '-')             { waveform.zoomBy (2.0); return true; }
    if (c == 'f')             { waveform.fit(); return true; }
    return false;
}

void VoxFrescoEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::ink);
    for (auto r : { topBar, libraryArea, layersArea, infoArea })
    {
        g.setColour (theme::panel);
        g.fillRect (r);
    }
    g.setColour (theme::line);
    g.fillRect (topBar.getX(), topBar.getBottom() - 1, topBar.getWidth(), 1);
    g.fillRect (libraryArea.getRight() - 1, libraryArea.getY(), 1, libraryArea.getHeight());
    g.fillRect (layersArea.getX(), layersArea.getY(), 1, layersArea.getHeight());
    g.fillRect (infoArea.getX(), infoArea.getY(), infoArea.getWidth(), 1);

    // Name, with a short brush stroke under it.
    g.setColour (theme::text);
    g.setFont (theme::font (24.0f, true));
    g.drawText ("VoxFresco", 18, topBar.getY(), 130, topBar.getHeight() - 4, juce::Justification::centredLeft);
    g.setGradientFill ({ theme::magenta, 18.0f, 0.0f, theme::cyan, 118.0f, 0.0f, false });
    g.fillRoundedRectangle (18.0f, (float) topBar.getBottom() - 14.0f, 100.0f, 3.0f, 1.5f);

    auto section = [&] (juce::Rectangle<int> r, const juce::String& title, const juce::String& body)
    {
        g.setColour (theme::text);
        g.setFont (theme::font (16.0f, true));
        g.drawText (title, r.removeFromTop (36).reduced (16, 0), juce::Justification::centredLeft);
        g.setColour (theme::muted);
        g.setFont (theme::font (14.0f));
        g.drawFittedText (body, r.reduced (16, 4), juce::Justification::topLeft, 8);
    };
    section (libraryArea, "Effects", {});
    section (layersArea, "Layers", "Each effect you paint will be listed here. Painting arrives in phase 2.");

    g.setColour (theme::line);
    g.drawRoundedRectangle (beatArea.toFloat().reduced (0.5f), 4.0f, 1.0f);
    g.setColour (theme::muted);
    g.setFont (theme::font (14.0f));
    g.drawText ("Beat lane arrives in phase 4", beatArea, juce::Justification::centred);

    g.setColour (processor.lastError.isNotEmpty() ? theme::red : theme::text);
    g.setFont (theme::font (15.0f));
    g.drawText (lastSummary, infoArea.reduced (18, 0), juce::Justification::centredLeft);
}

void VoxFrescoEditor::resized()
{
    processor.editorWidth = getWidth();
    processor.editorHeight = getHeight();

    auto r = getLocalBounds();
    topBar = r.removeFromTop (60);
    infoArea = r.removeFromBottom (110);
    libraryArea = r.removeFromLeft (200);
    layersArea = r.removeFromRight (200);

    auto top = topBar.reduced (0, 13);
    top.removeFromLeft (160);
    loadButton.setBounds (top.removeFromLeft (108));       top.removeFromLeft (8);
    captureButton.setBounds (top.removeFromLeft (112));    top.removeFromLeft (8);
    playButton.setBounds (top.removeFromLeft (80));        top.removeFromLeft (8);
    removeButton.setBounds (top.removeFromLeft (80));
    top.removeFromRight (14);
    output.setBounds (top.removeFromRight (108).expanded (0, 6));
    outputLabel.setBounds (top.removeFromRight (54));
    cpuLabel.setBounds (top.removeFromRight (84));
    sigLabel.setBounds (top.removeFromRight (44));
    bpmLabel.setBounds (top.removeFromRight (94));

    auto lib = libraryArea.withTrimmedTop (36).withTrimmedRight (1);
    libraryViewport.setBounds (lib);
    library.setSize (lib.getWidth(), library.getContentHeight());

    r.reduce (12, 8);
    toolbarArea = r.removeFromTop (30);
    auto tools = toolbarArea;
    zoomOut.setBounds (tools.removeFromLeft (36));   tools.removeFromLeft (4);
    zoomIn.setBounds (tools.removeFromLeft (36));    tools.removeFromLeft (4);
    fitButton.setBounds (tools.removeFromLeft (52)); tools.removeFromLeft (4);
    followButton.setBounds (tools.removeFromLeft (72));
    r.removeFromTop (8);
    beatArea = r.removeFromBottom (64);
    r.removeFromBottom (8);
    waveform.setBounds (r);
}
}
