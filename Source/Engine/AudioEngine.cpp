#include "AudioEngine.h"

namespace vf
{
void AudioEngine::prepare (double sr)
{
    // A take cannot continue across a sample rate change.
    if (sr != deviceRate && captureState == CaptureState::recording)
        captureState = CaptureState::finished;
    deviceRate = sr;
    fade = 0.0f;
}

void AudioEngine::setClip (AudioClip::Ptr clip)
{
    AudioClip::Ptr previous;          // released here, never on the audio thread
    const juce::ScopedLock owner (ownerLock);
    playRequested = false;
    pendingSeek = -1.0;
    previous = ownerClip;
    ownerClip = clip;
    {
        const juce::SpinLock::ScopedLockType sl (swapLock);
        std::swap (audioClip, clip);
        ++clipSerial;
    }
    publishedPosition = 0.0;
}

AudioClip::Ptr AudioEngine::getClip() const
{
    const juce::ScopedLock sl (ownerLock);
    return ownerClip;
}

void AudioEngine::armCapture (int numChannels, double maxSeconds)
{
    auto buffer = std::make_unique<juce::AudioBuffer<float>> (juce::jlimit (1, 2, numChannels),
                                                              (int) (maxSeconds * deviceRate));
    buffer->clear();
    playRequested = false;
    const juce::SpinLock::ScopedLockType sl (captureLock);
    capture.swap (buffer);
    written = 0;
    captureRate = deviceRate;
    captureState = CaptureState::armed;
}

AudioClip::Ptr AudioEngine::finishCapture()
{
    std::unique_ptr<juce::AudioBuffer<float>> buffer;
    double start = 0.0, rate = 0.0;
    int length = 0;
    {
        const juce::SpinLock::ScopedLockType sl (captureLock);
        buffer.swap (capture);
        start = captureStart;
        rate = captureRate;
        length = written;
        written = 0;
        captureState = CaptureState::idle;
    }
    if (buffer == nullptr || length == 0)
        return {};

    juce::AudioBuffer<float> take (buffer->getNumChannels(), length);
    for (int ch = 0; ch < take.getNumChannels(); ++ch)
        take.copyFrom (ch, 0, *buffer, ch, 0, length);
    return new AudioClip (std::move (take), rate, start, "Capture");
}

void AudioEngine::captureInput (const juce::AudioBuffer<float>& io, const Transport& t) noexcept
{
    const juce::SpinLock::ScopedTryLockType lock (captureLock);
    if (! lock.isLocked() || capture == nullptr)
        return;

    auto state = captureState.load();
    if (state != CaptureState::armed && state != CaptureState::recording)
        return;

    if (t.hasTimeline && ! t.isPlaying)
    {
        if (state == CaptureState::recording)
            captureState = CaptureState::finished;
        return;
    }

    if (state == CaptureState::armed)
    {
        captureStart = t.hasTimeline ? (double) t.timeInSamples / captureRate : 0.0;
        captureState = CaptureState::recording;
    }
    else if (t.hasTimeline && std::abs (t.timeInSamples - expectedTime) > 32)
    {
        // The DAW looped or jumped, so the audio is no longer contiguous.
        captureState = CaptureState::finished;
        return;
    }

    const int done = written;
    const int n = juce::jmin (io.getNumSamples(), capture->getNumSamples() - done);
    for (int ch = 0; ch < capture->getNumChannels(); ++ch)
        capture->copyFrom (ch, done, io, juce::jmin (ch, io.getNumChannels() - 1), 0, n);

    written = done + n;
    expectedTime = t.timeInSamples + io.getNumSamples();
    if (done + n >= capture->getNumSamples())
        captureState = CaptureState::finished;
}

// 4-point Hermite, so a clip plays at the right speed on any device rate.
static float readSample (const float* d, int length, double index) noexcept
{
    const int i = (int) index;
    const float f = (float) (index - i);
    auto at = [d, length] (int k) { return k >= 0 && k < length ? d[k] : 0.0f; };
    const float a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
    const float c1 = 0.5f * (c - a);
    const float c2 = a - 2.5f * b + 2.0f * c - 0.5f * e;
    const float c3 = 0.5f * (e - a) + 1.5f * (b - c);
    return ((c3 * f + c2) * f + c1) * f + b;
}

void AudioEngine::process (juce::AudioBuffer<float>& io, const Transport& t) noexcept
{
    if (io.getNumChannels() == 0)
        return;

    captureInput (io, t);   // before preview can overwrite the input

    const juce::SpinLock::ScopedTryLockType lock (swapLock);
    if (! lock.isLocked())
        return;             // clip is being swapped: pass the input through

    if (seenSerial != clipSerial)
    {
        seenSerial = clipSerial;
        position = 0.0;
        fade = 0.0f;
    }

    const auto* clip = audioClip.get();
    if (clip == nullptr)
    {
        playRequested = false;
        return;
    }

    const bool hostRunning = t.hasTimeline && t.isPlaying;
    if (hostRunning)
        playRequested = false;   // the DAW transport always wins

    const double sr = deviceRate;
    const double step = 1.0 / sr;
    const double length = clip->getLengthSeconds();
    const float fadeStep = (float) (1.0 / (fadeSeconds * sr));
    const auto& audio = clip->getAudio();
    const int clipSamples = audio.getNumSamples();

    for (int i = 0; i < io.getNumSamples(); ++i)
    {
        double seekTo = pendingSeek.load();
        if (seekTo >= 0.0 && fade <= 0.0f)
        {
            position = juce::jmin (seekTo, length);
            pendingSeek.compare_exchange_strong (seekTo, -1.0);
            seekTo = -1.0;
        }

        const bool wantSound = playRequested && seekTo < 0.0 && position < length;
        fade = wantSound ? juce::jmin (1.0f, fade + fadeStep)
                         : juce::jmax (0.0f, fade - fadeStep);
        if (fade <= 0.0f && ! wantSound)
        {
            if (position >= length && playRequested && seekTo < 0.0)
            {
                playRequested = false;
                position = 0.0;
            }
            continue;
        }

        // Fade the last few ms so a clip that ends mid-waveform doesn't click.
        const float tail = (float) juce::jlimit (0.0, 1.0, (length - position) / fadeSeconds);
        const double index = position * clip->getSampleRate();

        for (int ch = 0; ch < io.getNumChannels(); ++ch)
        {
            const float wet = tail * readSample (audio.getReadPointer (juce::jmin (ch, audio.getNumChannels() - 1)),
                                                 clipSamples, index);
            float* out = io.getWritePointer (ch);
            out[i] += fade * (wet - out[i]);
        }
        position += step;
    }

    publishedPosition = hostRunning ? (double) t.timeInSamples * step - clip->getTimelineStart()
                                    : position;
}
}
