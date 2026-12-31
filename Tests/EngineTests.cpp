#include "PluginProcessor.h"
#include "UI/TimelineMath.h"
#include <cstdlib>
#include <new>

// Counts heap allocations on this thread while audio is being processed.
static thread_local bool countAllocations = false;
static thread_local int allocations = 0;
void* operator new (std::size_t n)
{
    if (countAllocations) ++allocations;
    if (void* p = std::malloc (n != 0 ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

using namespace vf;

static juce::AudioBuffer<float> sine (int channels, int length, double sr, float gain = 0.5f)
{
    juce::AudioBuffer<float> b (channels, length);
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < length; ++i)
            b.setSample (c, i, gain * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / sr));
    return b;
}

static void run (AudioEngine& e, juce::AudioBuffer<float>& io, Transport t = {})
{
    countAllocations = true;
    e.process (io, t);
    countAllocations = false;
}

struct EngineTest : juce::UnitTest
{
    EngineTest() : juce::UnitTest ("engine") {}

    void runTest() override
    {
        const double sr = 48000.0;

        beginTest ("input passes through bit for bit when not previewing");
        {
            AudioEngine e; e.prepare (sr);
            e.setClip (new AudioClip (sine (1, 4800, sr), sr, 0.0, "a"));
            auto io = sine (2, 512, sr, 0.3f), original = io;
            run (e, io);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i) expectEquals (io.getSample (c, i), original.getSample (c, i));
        }

        for (int blockSize : { 1, 32, 441, 2048 })
        {
            beginTest ("preview plays the clip without clicks, block " + juce::String (blockSize));
            AudioEngine e; e.prepare (sr);
            e.setClip (new AudioClip (sine (1, 24000, sr), sr, 0.0, "a"));
            e.play();
            std::vector<float> out;
            auto process = [&] (int samples)
            {
                for (int done = 0; done < samples; done += blockSize)
                {
                    juce::AudioBuffer<float> io (2, blockSize); io.clear();
                    run (e, io);
                    for (int i = 0; i < blockSize; ++i) out.push_back (io.getSample (1, i));
                }
            };
            process (9600);
            expectWithinAbsoluteError (out[4000], 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * 4000 / sr), 1.0e-4f);
            e.seek (0.3137); process (4800);
            e.stop();        process (4800);
            expect (std::abs (out.back()) == 0.0f);
            e.play();        process (24000);   // runs off the end
            expect (! e.isPlaying());
            float largestStep = 0.0f;
            for (size_t i = 1; i < out.size(); ++i) largestStep = juce::jmax (largestStep, std::abs (out[i] - out[i - 1]));
            expectLessThan (largestStep, 0.02f);  // the sine itself steps by 0.0144
        }

        beginTest ("a 44.1 kHz clip plays at the right pitch on a 48 kHz device");
        {
            AudioEngine e; e.prepare (sr);
            e.setClip (new AudioClip (sine (1, 44100, 44100.0), 44100.0, 0.0, "a"));
            e.play();
            juce::AudioBuffer<float> io (1, 24000); io.clear();
            run (e, io);
            expectWithinAbsoluteError (io.getSample (0, 12000),
                                       0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * 0.25), 1.0e-3f);
        }

        beginTest ("capture keeps the input exactly and records its timeline position");
        {
            AudioEngine e; e.prepare (sr);
            e.armCapture (2, 2.0);
            const auto source = sine (2, 4096, sr);
            juce::AudioBuffer<float> stopped (2, 512); stopped.clear();
            run (e, stopped, { true, false, 0 });
            expect (e.getCaptureState() == AudioEngine::CaptureState::armed);
            for (int pos = 0; pos < 4096; pos += 512)
            {
                juce::AudioBuffer<float> io (2, 512);
                for (int c = 0; c < 2; ++c) io.copyFrom (c, 0, source, c, pos, 512);
                run (e, io, { true, true, 96000 + pos });
            }
            run (e, stopped, { true, false, 100096 });
            expect (e.getCaptureState() == AudioEngine::CaptureState::finished);
            auto clip = e.finishCapture();
            expect (clip != nullptr);
            expectEquals (clip->getAudio().getNumSamples(), 4096);
            expectEquals (clip->getTimelineStart(), 2.0);
            for (int i = 0; i < 4096; ++i) expectEquals (clip->getAudio().getSample (1, i), source.getSample (1, i));
        }

        beginTest ("capture ends when the DAW loops, and when the buffer is full");
        {
            AudioEngine e; e.prepare (sr);
            juce::AudioBuffer<float> io (1, 512); io.clear();
            e.armCapture (1, 1.0);
            run (e, io, { true, true, 48000 });
            run (e, io, { true, true, 0 });
            expect (e.getCaptureState() == AudioEngine::CaptureState::finished);
            expectEquals (e.finishCapture()->getAudio().getNumSamples(), 512);
            e.armCapture (1, 0.015);                    // 720 samples
            run (e, io); run (e, io); run (e, io);
            expectEquals (e.finishCapture()->getAudio().getNumSamples(), 720);
        }

        beginTest ("the audio thread never allocates");
        expectEquals (allocations, 0);

        beginTest ("project save and restore keeps the audio, position and output level");
        {
            VoxFrescoProcessor a;
            a.engine.setClip (new AudioClip (sine (2, 9600, sr, 1.5f), sr, 3.25, "hot take"));
            a.parameters.getParameter ("output")->setValueNotifyingHost (0.5f);
            juce::MemoryBlock state;
            a.getStateInformation (state);
            VoxFrescoProcessor b;
            b.setStateInformation (state.getData(), (int) state.getSize());
            auto clip = b.engine.getClip();
            expect (clip != nullptr);
            expectEquals (clip->getName(), juce::String ("hot take"));
            expectEquals (clip->getTimelineStart(), 3.25);
            expectEquals (clip->getAudio().getNumSamples(), 9600);
            expectWithinAbsoluteError (clip->getPeakLevel(), 1.5f, 1.0e-3f);
            expectWithinAbsoluteError (b.parameters.getParameter ("output")->getValue(), 0.5f, 1.0e-3f);
            b.setStateInformation ("junk", 4);
            expect (b.engine.getClip() != nullptr);
        }

        beginTest ("loading leaves the source file unchanged and rejects non-audio");
        {
            auto file = juce::File::createTempFile (".wav");
            {
                std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
                auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions{}
                                  .withSampleRate (sr).withNumChannels (1).withBitsPerSample (24));
                writer->writeFromAudioSampleBuffer (sine (1, 4800, sr), 0, 4800);
            }
            juce::MemoryBlock before, after;
            file.loadFileAsData (before);
            juce::String error;
            auto clip = AudioClip::load (file, error);
            file.loadFileAsData (after);
            expect (clip != nullptr && before == after);
            expectEquals (clip->getAudio().getNumSamples(), 4800);
            file.replaceWithText ("not audio");
            expect (AudioClip::load (file, error) == nullptr && error.isNotEmpty());
            file.deleteFile();
        }

        beginTest ("zoom keeps the anchor in place and stays inside the clip");
        {
            TimelineView v; v.fit (100.0);
            v.zoom (0.1, 50.0);
            expectWithinAbsoluteError (v.timeToX (50.0, 1000.0), 500.0, 1.0e-6);
            v.zoom (100.0, 50.0);
            expectEquals (v.start, 0.0);
            expectEquals (v.length, 100.0);
        }
    }
};
static EngineTest engineTest;

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runAllTests();
    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes += runner.getResult (i)->passes;
    }
    std::printf ("\n%d checks passed, %d failed\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
