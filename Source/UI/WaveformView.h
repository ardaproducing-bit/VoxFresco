#pragma once
#include "../PluginProcessor.h"
#include "TimelineMath.h"
#include "Theme.h"

namespace vf
{
/** Ruler, beat grid, waveform, playhead and scrollbar. */
class WaveformView : public juce::Component,
                     public juce::FileDragAndDropTarget,
                     private juce::ScrollBar::Listener
{
public:
    explicit WaveformView (VoxFrescoProcessor&);

    void update();                 // called by the editor timer
    void zoomBy (double factor);
    void fit();
    bool followPlayhead = true;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    const TimelineView& getView() const { return view; }

private:
    static constexpr int rulerHeight = 28, scrollHeight = 14;
    void scrollBarMoved (juce::ScrollBar*, double newStart) override;
    void viewChanged();
    void renderImage (float scale);
    void paintCaptureInProgress (juce::Graphics&, juce::Rectangle<int>);

    VoxFrescoProcessor& processor;
    TimelineView view;
    juce::ScrollBar scrollBar { false };
    juce::Image cache;             // the static picture; the playhead is drawn over it
    AudioClip::Ptr shownClip;
    double shownBpm = 0.0;
    int shownBeats = 0, playheadX = -1;
};
}
