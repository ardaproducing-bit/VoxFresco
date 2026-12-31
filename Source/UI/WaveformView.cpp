#include "WaveformView.h"

namespace vf
{
WaveformView::WaveformView (VoxFrescoProcessor& p) : processor (p)
{
    scrollBar.setAutoHide (false);
    scrollBar.addListener (this);
    addAndMakeVisible (scrollBar);
    setTitle ("Vocal waveform");
}

void WaveformView::viewChanged()
{
    view.clamp();
    scrollBar.setRangeLimits (0.0, view.total, juce::dontSendNotification);
    scrollBar.setCurrentRange (view.start, view.length, juce::dontSendNotification);
    cache = {};
    repaint();
}

void WaveformView::zoomBy (double factor)
{
    const double play = processor.engine.getPosition();
    const bool playheadVisible = play >= view.start && play <= view.start + view.length;
    view.zoom (factor, playheadVisible ? play : view.start + view.length * 0.5);
    viewChanged();
}

void WaveformView::fit()
{
    view.fit (shownClip != nullptr ? shownClip->getLengthSeconds() : 10.0);
    viewChanged();
}

void WaveformView::scrollBarMoved (juce::ScrollBar*, double newStart)
{
    view.start = newStart;
    followPlayhead = false;
    viewChanged();
}

void WaveformView::update()
{
    if (auto clip = processor.engine.getClip(); clip != shownClip)
    {
        shownClip = clip;
        fit();
    }
    if (processor.bpm != shownBpm || processor.timeSigTop != shownBeats)
    {
        shownBpm = processor.bpm;
        shownBeats = processor.timeSigTop;
        cache = {};
        repaint();
    }
    if (processor.engine.getCaptureState() == AudioEngine::CaptureState::recording)
        repaint();

    const double play = processor.engine.getPosition();
    const bool moving = processor.engine.isPlaying() || processor.hostIsPlaying;
    if (followPlayhead && moving && shownClip != nullptr && view.length < view.total
        && play >= 0.0 && play <= view.total && (play < view.start || play > view.start + view.length * 0.95))
    {
        view.start = play - view.length * 0.05;
        viewChanged();
    }
    const int x = shownClip != nullptr ? juce::roundToInt (view.timeToX (play, getWidth())) : -1;
    if (x != playheadX)
    {
        repaint (playheadX - 8, 0, 16, getHeight());
        repaint (x - 8, 0, 16, getHeight());
        playheadX = x;
    }
}

void WaveformView::resized()
{
    scrollBar.setBounds (getLocalBounds().removeFromBottom (scrollHeight));
    viewChanged();
}

void WaveformView::renderImage (float scale)
{
    const int w = getWidth(), h = getHeight() - scrollHeight;
    cache = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (w * scale)),
                         juce::jmax (1, juce::roundToInt (h * scale)), true);
    juce::Graphics g (cache);
    g.addTransform (juce::AffineTransform::scale (scale));
    g.fillAll (theme::ink);

    auto area = juce::Rectangle<int> (w, h);
    auto ruler = area.removeFromTop (rulerHeight);
    g.setColour (theme::panel);
    g.fillRect (ruler);

    if (shownClip == nullptr)
        return;

    // Beat grid, aligned to the project's bar 1 (constant tempo assumed).
    const double beat = 60.0 / shownBpm * 4.0 / processor.timeSigBottom;
    const int perBar = juce::jmax (1, shownBeats);
    const double offset = shownClip->getTimelineStart();
    const double pxPerBeat = beat / view.length * w;

    int stride = 1;                              // in beats
    if (pxPerBeat < 14.0)
    {
        stride = perBar;
        while (pxPerBeat * stride < 48.0) stride *= 2;
    }
    const auto first = (juce::int64) std::floor ((view.start + offset) / beat / stride) * stride;
    for (auto b = first; ; b += stride)
    {
        const double x = view.timeToX (b * beat - offset, w);
        if (x > w) break;
        const bool bar = ((b % perBar) + perBar) % perBar == 0;
        g.setColour (bar ? theme::line.brighter (0.25f) : theme::line.withAlpha (0.55f));
        g.fillRect ((float) x, bar ? 0.0f : (float) rulerHeight * 0.6f, 1.0f, (float) h);

        if (bar || pxPerBeat >= 44.0)
        {
            const auto barNumber = (juce::int64) std::floor ((double) b / perBar) + 1;
            const int beatNumber = (int) (((b % perBar) + perBar) % perBar) + 1;
            g.setColour (bar ? theme::text : theme::muted);
            g.setFont (theme::font (13.0f, bar));
            g.drawText (bar ? juce::String (barNumber) : juce::String (barNumber) + "." + juce::String (beatNumber),
                        juce::Rectangle<float> ((float) x + 5.0f, 2.0f, 48.0f, 16.0f), juce::Justification::left);
        }
    }

    // Waveform: one min/max column per device pixel, with a soft glow behind.
    const float mid = (float) area.getCentreY();
    const float half = area.getHeight() * 0.46f;
    const double sr = shownClip->getSampleRate();
    const int columns = juce::roundToInt (w * scale);
    juce::RectangleList<float> core, glow;

    for (int i = 0; i < columns; ++i)
    {
        const double x = i / (double) scale;
        const double t0 = view.xToTime (x, w), t1 = view.xToTime (x + 1.0 / scale, w);
        if (t0 >= shownClip->getLengthSeconds()) break;
        const int s0 = (int) (t0 * sr);
        const auto r = shownClip->getMinMax (s0, juce::jmax (s0 + 1, (int) (t1 * sr)));
        const float top = mid - juce::jlimit (-1.0f, 1.0f, r.getEnd()) * half;
        const float bottom = mid - juce::jlimit (-1.0f, 1.0f, r.getStart()) * half;
        const juce::Rectangle<float> column ((float) x, top, 1.0f / scale, juce::jmax (1.0f, bottom - top));
        core.addWithoutMerging (column);
        glow.addWithoutMerging (column.expanded (0.0f, 4.0f));
    }

    juce::ColourGradient gradient (theme::magenta, 0.0f, mid - half, theme::magenta, 0.0f, mid + half, false);
    gradient.addColour (0.5, theme::violet.brighter (0.5f));
    g.setColour (theme::violet.withAlpha (0.2f));
    g.fillRectList (glow);
    g.setGradientFill (gradient);
    g.fillRectList (core);
}

void WaveformView::paintCaptureInProgress (juce::Graphics& g, juce::Rectangle<int> area)
{
    // Shows the whole take so far. Reads only samples the audio thread has finished writing.
    const auto* buffer = processor.engine.getCaptureBuffer();
    const int n = processor.engine.getCapturedSamples();
    if (buffer == nullptr || n == 0) return;

    g.setColour (theme::ink);
    g.fillRect (area);
    g.setColour (theme::red);
    const float mid = (float) area.getCentreY(), half = area.getHeight() * 0.46f;
    for (int x = 0; x < area.getWidth(); ++x)
    {
        const int a = (int) ((juce::int64) n * x / area.getWidth());
        const int b = (int) ((juce::int64) n * (x + 1) / area.getWidth());
        // Sparse scan keeps a five-minute take cheap to draw.
        float peak = 0.0f;
        for (int s = a; s < b; s += juce::jmax (1, (b - a) / 64))
            peak = juce::jmax (peak, std::abs (buffer->getSample (0, s)));
        const float e = juce::jmax (0.5f, juce::jmin (1.0f, peak) * half);
        g.fillRect ((float) x, mid - e, 1.0f, 2.0f * e);
    }
    g.setColour (theme::text);
    g.setFont (theme::font (16.0f, true));
    g.drawText ("Recording " + juce::String (n / processor.engine.getDeviceSampleRate(), 1) + " s",
                area.reduced (14), juce::Justification::topLeft);
}

void WaveformView::paint (juce::Graphics& g)
{
    const float scale = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! cache.isValid())
        renderImage (scale);
    g.drawImage (cache, juce::Rectangle<float> (0, 0, (float) getWidth(), (float) (getHeight() - scrollHeight)));
}

void WaveformView::paintOverChildren (juce::Graphics& g)
{
    auto area = getLocalBounds().withTrimmedBottom (scrollHeight).withTrimmedTop (rulerHeight);
    const auto state = processor.engine.getCaptureState();

    if (state == AudioEngine::CaptureState::recording)
        return paintCaptureInProgress (g, area);

    if (shownClip == nullptr || state == AudioEngine::CaptureState::armed)
    {
        const bool armed = state == AudioEngine::CaptureState::armed;
        g.setColour (armed ? theme::red : theme::text);
        g.setFont (theme::font (22.0f, true));
        g.drawText (armed ? "Press play in your DAW" : "Drop a vocal here",
                    area.withTrimmedBottom (28), juce::Justification::centred);
        g.setColour (theme::muted);
        g.setFont (theme::font (15.0f));
        g.drawText (armed ? "Recording starts with the transport and stops when it stops."
                          : "Or use Load vocal, or Capture to record the track this plugin is on.",
                    area.withTrimmedTop (32), juce::Justification::centred);
        return;
    }

    const double x = view.timeToX (processor.engine.getPosition(), getWidth());
    if (x >= 0.0 && x <= getWidth())
    {
        g.setColour (theme::cyan.withAlpha (0.25f));
        g.fillRect ((float) x - 3.0f, 0.0f, 6.0f, (float) (getHeight() - scrollHeight));
        g.setColour (theme::cyan);
        g.fillRect ((float) x - 0.75f, 0.0f, 1.5f, (float) (getHeight() - scrollHeight));
    }
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (shownClip != nullptr && ! processor.hostIsPlaying)
    {
        processor.engine.seek (view.xToTime (e.position.x, getWidth()));
        repaint();
    }
}
void WaveformView::mouseDrag (const juce::MouseEvent& e) { mouseDown (e); }

void WaveformView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isCommandDown())
    {
        view.zoom (std::pow (0.5, wheel.deltaY * 2.0), view.xToTime (e.position.x, getWidth()));
    }
    else
    {
        const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
        view.start -= delta * view.length * 0.5;
        followPlayhead = false;
    }
    viewChanged();
}

void WaveformView::mouseMagnify (const juce::MouseEvent& e, float factor)
{
    view.zoom (1.0 / factor, view.xToTime (e.position.x, getWidth()));
    viewChanged();
}

bool WaveformView::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
}
void WaveformView::filesDropped (const juce::StringArray& files, int, int)
{
    processor.loadFileAsync (juce::File (files[0]));
}
}
