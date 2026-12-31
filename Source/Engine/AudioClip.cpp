#include "AudioClip.h"

namespace vf
{
AudioClip::AudioClip (juce::AudioBuffer<float> in, double sr, double start, juce::String n)
    : audio (std::move (in)), sampleRate (sr), timelineStart (start), name (std::move (n))
{
    const int length = audio.getNumSamples();
    peakLevel = audio.getMagnitude (0, length);
    peaks.reserve ((size_t) (length / samplesPerPeak + 1));

    for (int pos = 0; pos < length; pos += samplesPerPeak)
    {
        const int n2 = juce::jmin (samplesPerPeak, length - pos);
        auto r = audio.findMinMax (0, pos, n2);
        for (int ch = 1; ch < audio.getNumChannels(); ++ch)
            r = r.getUnionWith (audio.findMinMax (ch, pos, n2));
        peaks.push_back (r);
    }
}

juce::Range<float> AudioClip::getMinMax (int start, int end) const noexcept
{
    start = juce::jlimit (0, audio.getNumSamples(), start);
    end   = juce::jlimit (start, audio.getNumSamples(), end);
    if (end == start) return {};

    juce::Range<float> result;
    bool first = true;
    auto add = [&] (juce::Range<float> r) { result = first ? r : result.getUnionWith (r); first = false; };

    if (end - start >= 2 * samplesPerPeak)
    {
        for (int i = start / samplesPerPeak; i <= (end - 1) / samplesPerPeak; ++i)
            add (peaks[(size_t) i]);
    }
    else
    {
        for (int ch = 0; ch < audio.getNumChannels(); ++ch)
            add (audio.findMinMax (ch, start, end - start));
    }
    return result;
}

const juce::MemoryBlock& AudioClip::getEncoded() const
{
    const juce::ScopedLock sl (encodeLock);

    if (encoded.isEmpty())
    {
        // Float audio above 0 dBFS is scaled down for FLAC and scaled back on load.
        juce::AudioBuffer<float> copy;
        copy.makeCopyOf (audio);
        copy.applyGain (1.0f / getEncodeGain());

        juce::MemoryBlock block;
        {
            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (block, false);
            juce::FlacAudioFormat flac;
            auto writer = flac.createWriterFor (stream, juce::AudioFormatWriterOptions{}
                                                            .withSampleRate (sampleRate)
                                                            .withNumChannels (copy.getNumChannels())
                                                            .withBitsPerSample (24));
            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (copy, 0, copy.getNumSamples()))
                return encoded;
        }
        encoded = std::move (block);
    }
    return encoded;
}

static AudioClip::Ptr readAll (juce::AudioFormatReader& reader, float gain, double start,
                               const juce::String& name, juce::String& error)
{
    if (reader.sampleRate <= 0 || reader.lengthInSamples <= 0 || reader.numChannels == 0)
    {
        error = "That file has no audio in it.";
        return {};
    }
    if ((double) reader.lengthInSamples / reader.sampleRate > AudioClip::maxSeconds)
    {
        error = "That file is longer than 10 minutes. Trim it and load it again.";
        return {};
    }
    juce::AudioBuffer<float> buffer (juce::jmin (2, (int) reader.numChannels), (int) reader.lengthInSamples);
    if (! reader.read (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), 0, buffer.getNumSamples()))
    {
        error = "The file could not be read. It may be damaged.";
        return {};
    }
    if (gain != 1.0f) buffer.applyGain (gain);
    return new AudioClip (std::move (buffer), reader.sampleRate, start, name);
}

AudioClip::Ptr AudioClip::decode (const juce::MemoryBlock& data, float gain, double start, const juce::String& name)
{
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> reader (
        flac.createReaderFor (new juce::MemoryInputStream (data, false), true));
    juce::String error;
    return reader != nullptr ? readAll (*reader, gain, start, name, error) : Ptr{};
}

AudioClip::Ptr AudioClip::load (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Couldn't open " + file.getFileName() + ". Use a WAV, AIFF, FLAC, Ogg or MP3 file.";
        return {};
    }
    return readAll (*reader, 1.0f, 0.0, file.getFileNameWithoutExtension(), error);
}
}
