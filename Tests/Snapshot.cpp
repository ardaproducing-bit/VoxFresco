// Renders the editor to a PNG: Snapshot <vocal file or -> <out.png> [bpm]
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    if (argc < 3) return 1;
    juce::ScopedJuceInitialiser_GUI gui;
    vf::VoxFrescoProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    if (juce::String (argv[1]) != "-")
    {
        juce::String error;
        auto clip = vf::AudioClip::load (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]), error);
        if (clip == nullptr) return 2;
        processor.engine.setClip (clip);
        processor.engine.seek (clip->getLengthSeconds() * 0.37);
        juce::AudioBuffer<float> block (2, 512);
        juce::MidiBuffer midi;
        processor.processBlock (block, midi);
    }
    if (argc > 3) processor.bpm = juce::String (argv[3]).getDoubleValue();
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    static_cast<vf::VoxFrescoEditor*> (editor.get())->refresh();
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    return juce::PNGImageFormat().writeImageToStream (image, stream) ? 0 : 3;
}
