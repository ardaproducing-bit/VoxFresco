#pragma once
#include "AudioClip.h"
#include <atomic>

namespace vf
{
struct Transport
{
    bool hasTimeline = false;   // false in the standalone app
    bool isPlaying = false;
    juce::int64 timeInSamples = 0;
};

/** Preview playback and input capture.
    process() runs on the audio thread and never allocates, frees or waits.
    Every other method belongs to a non-audio thread. */
class AudioEngine
{
public:
    enum class CaptureState { idle, armed, recording, finished };

    void prepare (double sampleRate);
    void process (juce::AudioBuffer<float>&, const Transport&) noexcept;

    void setClip (AudioClip::Ptr);
    AudioClip::Ptr getClip() const;

    void play()                  { playRequested = true; }
    void stop()                  { playRequested = false; }
    void seek (double seconds)   { pendingSeek = juce::jmax (0.0, seconds); }
    bool isPlaying() const       { return playRequested; }
    /** Seconds from the start of the clip. */
    double getPosition() const   { return publishedPosition; }

    void armCapture (int numChannels, double maxSeconds);
    CaptureState getCaptureState() const { return captureState; }
    int getCapturedSamples() const       { return written; }
    /** Ends a capture and returns it, or nullptr if nothing was recorded. */
    AudioClip::Ptr finishCapture();
    /** Non-audio thread only, for drawing the take while it records. */
    const juce::AudioBuffer<float>* getCaptureBuffer() const { return capture.get(); }
    double getDeviceSampleRate() const { return deviceRate; }

private:
    void captureInput (const juce::AudioBuffer<float>&, const Transport&) noexcept;

    static constexpr double fadeSeconds = 0.005;
    std::atomic<double> deviceRate { 44100.0 };

    // Clip: ownerClip is for readers, audioClip for the audio thread. The spin
    // lock is only taken to swap, so reading the clip never blocks audio.
    mutable juce::CriticalSection ownerLock;
    juce::SpinLock swapLock;
    AudioClip::Ptr ownerClip, audioClip;
    int clipSerial = 0, seenSerial = 0;

    std::atomic<bool> playRequested { false };
    std::atomic<double> pendingSeek { -1.0 }, publishedPosition { 0.0 };
    double position = 0.0;  // audio thread
    float fade = 0.0f;      // audio thread, 0 = input, 1 = clip

    juce::SpinLock captureLock;
    std::unique_ptr<juce::AudioBuffer<float>> capture;
    std::atomic<CaptureState> captureState { CaptureState::idle };
    std::atomic<int> written { 0 };
    double captureStart = 0.0, captureRate = 44100.0;
    juce::int64 expectedTime = 0;
};
}
