#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace vf
{
static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    return { std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "output", 1 }, "Output",
        juce::NormalisableRange<float> (-60.0f, 12.0f, 0.1f, 2.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")) };
}

VoxFrescoProcessor::VoxFrescoProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "params", makeLayout())
{
    outputDb = parameters.getRawParameterValue ("output");
    startTimerHz (15);   // finishes captures even while the editor is closed
}

VoxFrescoProcessor::~VoxFrescoProcessor()
{
    stopTimer();
    loader.removeAllJobs (true, 10000);
}

bool VoxFrescoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void VoxFrescoProcessor::prepareToPlay (double sr, int block)
{
    engine.prepare (sr);
    load.reset (sr, block);
    outputGain.reset (sr, 0.02);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputDb->load(), -60.0f));
}

void VoxFrescoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals noDenormals;
    const juce::AudioProcessLoadMeasurer::ScopedTimer timer (load, buffer.getNumSamples());

    Transport t;
    bool gotTempo = false;
    if (wrapperType != wrapperType_Standalone)
        if (auto* head = getPlayHead())
            if (const auto pos = head->getPosition())
            {
                if (const auto samples = pos->getTimeInSamples())
                {
                    t.hasTimeline = true;
                    t.timeInSamples = *samples;
                    t.isPlaying = pos->getIsPlaying() || pos->getIsRecording();
                }
                if (const auto b = pos->getBpm(); b && *b > 0)
                {
                    bpm = *b;
                    gotTempo = true;
                }
                if (const auto sig = pos->getTimeSignature())
                {
                    timeSigTop = sig->numerator;
                    timeSigBottom = sig->denominator;
                }
            }
    hostProvidesTempo = gotTempo;
    hostIsPlaying = t.hasTimeline && t.isPlaying;
    hasHostTimeline = t.hasTimeline;

    engine.process (buffer, t);

    outputGain.setTargetValue (juce::Decibels::decibelsToGain (outputDb->load(), -60.0f));
    outputGain.applyGain (buffer, buffer.getNumSamples());
}

void VoxFrescoProcessor::loadFileAsync (const juce::File& file)
{
    const int generation = ++loadGeneration;
    juce::WeakReference<VoxFrescoProcessor> safeThis (this);
    lastError.clear();

    loader.addJob ([safeThis, file, generation]
    {
        juce::String error;
        auto clip = AudioClip::load (file, error);
        juce::MessageManager::callAsync ([safeThis, clip, error, generation]
        {
            // Ignore results overtaken by a newer load, capture or project restore.
            if (safeThis == nullptr || generation != safeThis->loadGeneration) return;
            safeThis->lastError = error;
            if (clip == nullptr) return;
            safeThis->engine.setClip (clip);
            safeThis->updateHostDisplay (juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged (true));
        });
    });
}

void VoxFrescoProcessor::startCapture()
{
    ++loadGeneration;
    lastError.clear();
    engine.armCapture (getTotalNumInputChannels(), maxCaptureSeconds);
}

void VoxFrescoProcessor::stopCapture()
{
    if (engine.getCaptureState() == AudioEngine::CaptureState::idle) return;
    if (auto clip = engine.finishCapture())
    {
        engine.setClip (clip);
        updateHostDisplay (juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged (true));
    }
}

void VoxFrescoProcessor::clearClip()
{
    ++loadGeneration;
    engine.setClip (nullptr);
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged (true));
}

void VoxFrescoProcessor::timerCallback()
{
    if (engine.getCaptureState() == AudioEngine::CaptureState::finished)
        stopCapture();
}

void VoxFrescoProcessor::getStateInformation (juce::MemoryBlock& out)
{
    juce::ValueTree state ("VoxFresco");
    state.setProperty ("version", 1, nullptr);
    state.setProperty ("bpm", bpm.load(), nullptr);
    state.setProperty ("width", editorWidth, nullptr);
    state.setProperty ("height", editorHeight, nullptr);
    state.appendChild (parameters.copyState(), nullptr);

    if (auto clip = engine.getClip())
    {
        juce::ValueTree c ("clip");
        c.setProperty ("name", clip->getName(), nullptr);
        c.setProperty ("start", clip->getTimelineStart(), nullptr);
        c.setProperty ("gain", clip->getEncodeGain(), nullptr);
        c.setProperty ("flac", juce::var (clip->getEncoded()), nullptr);
        state.appendChild (c, nullptr);
    }
    juce::MemoryOutputStream stream (out, false);
    state.writeToStream (stream);
}

void VoxFrescoProcessor::setStateInformation (const void* data, int size)
{
    const auto state = juce::ValueTree::readFromData (data, (size_t) size);
    if (! state.hasType ("VoxFresco")) return;

    ++loadGeneration;
    engine.finishCapture();   // a restore replaces any take in progress
    bpm = juce::jlimit (20.0, 400.0, (double) state.getProperty ("bpm", 120.0));
    editorWidth  = state.getProperty ("width", 1280);
    editorHeight = state.getProperty ("height", 760);
    if (const auto p = state.getChildWithName ("params"); p.isValid())
        parameters.replaceState (p.createCopy());

    AudioClip::Ptr clip;
    if (const auto c = state.getChildWithName ("clip"); c.isValid())
        if (auto* block = c["flac"].getBinaryData())
            clip = AudioClip::decode (*block, c["gain"], c["start"], c["name"].toString());
    engine.setClip (clip);
}

juce::AudioProcessorEditor* VoxFrescoProcessor::createEditor() { return new VoxFrescoEditor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new vf::VoxFrescoProcessor(); }
