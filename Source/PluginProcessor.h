#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/AudioEngine.h"

namespace vf
{
class VoxFrescoProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    static constexpr double maxCaptureSeconds = 300.0;

    VoxFrescoProcessor();
    ~VoxFrescoProcessor() override;

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VoxFresco"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void loadFileAsync (const juce::File&);
    void startCapture();
    /** Stops an armed or running capture and keeps what was recorded. */
    void stopCapture();
    void clearClip();

    AudioEngine engine;
    juce::AudioProcessorValueTreeState parameters;
    juce::AudioProcessLoadMeasurer load;

    // Published by the audio thread.
    std::atomic<double> bpm { 120.0 };
    std::atomic<int> timeSigTop { 4 }, timeSigBottom { 4 };
    std::atomic<bool> hostProvidesTempo { false }, hostIsPlaying { false }, hasHostTimeline { false };

    // Message thread only.
    juce::String lastError;
    int editorWidth = 1280, editorHeight = 760;

private:
    void timerCallback() override;

    juce::ThreadPool loader { juce::ThreadPoolOptions{}.withNumberOfThreads (1) };
    std::atomic<int> loadGeneration { 0 };
    juce::SmoothedValue<float> outputGain;
    std::atomic<float>* outputDb = nullptr;

    JUCE_DECLARE_WEAK_REFERENCEABLE (VoxFrescoProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxFrescoProcessor)
};
}
