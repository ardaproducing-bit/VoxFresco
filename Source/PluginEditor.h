#pragma once
#include "PluginProcessor.h"
#include "UI/WaveformView.h"
#include "Effects/EffectRegistry.h"

namespace vf
{
/** Read-only effect catalogue with collapsible categories. */
class EffectLibrary : public juce::Component, public juce::TooltipClient
{
public:
    EffectLibrary();
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    int getContentHeight() const;
    void updateHeight();

private:
    struct Row { int category; const EffectInfo* effect; };
    static constexpr int headerHeight = 30, effectHeight = 26;
    std::vector<Row> rows() const;
    const Row* rowAt (int y, std::vector<Row>&) const;
    std::array<bool, categories.size()> open {};
};

class VoxFrescoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VoxFrescoEditor (VoxFrescoProcessor&);
    ~VoxFrescoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void refresh() { timerCallback(); }

private:
    void timerCallback() override;
    void chooseFile();
    void togglePlay();
    void toggleCapture();
    juce::String clipSummary() const;

    VoxFrescoProcessor& processor;
    theme::LookAndFeel look;
    juce::TooltipWindow tooltips { this, 500 };

    juce::TextButton loadButton { "Load vocal" }, captureButton { "Capture" }, playButton { "Play" },
                     removeButton { "Remove" }, zoomOut { "-" }, zoomIn { "+" }, fitButton { "Fit" },
                     followButton { "Follow" };
    juce::Label bpmLabel, sigLabel, cpuLabel, outputLabel;
    juce::Slider output;
    juce::AudioProcessorValueTreeState::SliderAttachment outputAttachment;

    WaveformView waveform;
    EffectLibrary library;
    juce::Viewport libraryViewport;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> topBar, libraryArea, layersArea, toolbarArea, beatArea, infoArea;
    int ticks = 0;
    juce::String lastSummary;
};
}
