#pragma once
#include <juce_audio_formats/juce_audio_formats.h>

namespace vf
{
/** An immutable piece of audio (a loaded file or a capture).
    Nothing ever writes to the samples after construction, so the original
    recording cannot be altered and any thread may read it. */
class AudioClip : public juce::ReferenceCountedObject
{
public:
    using Ptr = juce::ReferenceCountedObjectPtr<AudioClip>;
    static constexpr int samplesPerPeak = 64;
    static constexpr double maxSeconds = 600.0;

    AudioClip (juce::AudioBuffer<float> audioIn, double sampleRateIn,
               double timelineStartIn, juce::String nameIn);

    const juce::AudioBuffer<float>& getAudio() const noexcept { return audio; }
    double getSampleRate() const noexcept     { return sampleRate; }
    /** Where sample 0 sits on the DAW timeline, in seconds. */
    double getTimelineStart() const noexcept  { return timelineStart; }
    const juce::String& getName() const noexcept { return name; }
    double getLengthSeconds() const noexcept  { return audio.getNumSamples() / sampleRate; }
    float getPeakLevel() const noexcept       { return peakLevel; }

    /** Min and max across all channels for the half-open sample range. */
    juce::Range<float> getMinMax (int startSample, int endSample) const noexcept;

    /** FLAC (24-bit) copy used for saving inside the DAW project. Encoded once. */
    const juce::MemoryBlock& getEncoded() const;
    static Ptr decode (const juce::MemoryBlock&, float gain, double timelineStart, const juce::String& name);
    float getEncodeGain() const noexcept { return juce::jmax (1.0f, peakLevel); }

    /** Reads WAV, AIFF, FLAC, Ogg or MP3. Returns nullptr and fills error on failure. */
    static Ptr load (const juce::File&, juce::String& error);

private:
    const juce::AudioBuffer<float> audio;
    const double sampleRate, timelineStart;
    const juce::String name;
    float peakLevel = 0.0f;
    std::vector<juce::Range<float>> peaks;
    mutable juce::CriticalSection encodeLock;
    mutable juce::MemoryBlock encoded;
};
}
