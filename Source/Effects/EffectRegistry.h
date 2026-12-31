#pragma once
#include <juce_graphics/juce_graphics.h>
#include <array>

namespace vf
{
struct EffectInfo
{
    const char* id;            // permanent: saved projects and presets refer to it
    const char* name;
    const char* category;
    const char* description;
    juce::uint32 colour;
    int phase;                 // development phase that adds the DSP
};

inline constexpr std::array<const char*, 7> categories
    { "Vocal FX", "Reverb", "Delay", "Creative FX", "Pitch & Voice", "Beat FX", "Mixing Tools" };

inline constexpr EffectInfo effects[] = {
    { "tape_stop",  "Tape Stop",   "Vocal FX", "Slows to a halt like a tape machine", 0xffff8a3d, 3 },
    { "tape_start", "Tape Start",  "Vocal FX", "Spins up into the word",              0xffffb03d, 3 },
    { "stutter",    "Stutter",     "Vocal FX", "Repeats a slice on the beat",         0xff3fd9e8, 3 },
    { "chop",       "Chop",        "Vocal FX", "Rhythmic gating",                     0xff3fb6e8, 3 },
    { "reverse",    "Reverse",     "Vocal FX", "Plays the region backwards",          0xff4d8dff, 3 },
    { "phone",      "Phone",       "Vocal FX", "Telephone and radio tone",            0xffb8c46a, 3 },
    { "dirt",       "Dirt",        "Vocal FX", "Saturation and bit reduction",        0xffff5a4d, 3 },
    { "backverb",   "Backverb",    "Reverb",   "Reverse swell into the word",         0xffa56bff, 3 },
    { "verb_throw", "Reverb Throw","Reverb",   "Room, plate or hall on one word",     0xff8f7bff, 3 },
    { "riser",      "Reverb Riser","Reverb",   "Builds toward the next drop",         0xffc86bff, 5 },
    { "throw",      "Delay Throw", "Delay",    "Echo off the end of a word",          0xffff4fb0, 3 },
    { "doubler",    "Doubler",     "Pitch & Voice", "Wide second take",               0xff56e0a0, 3 },
    { "pitch",      "Pitch Shift", "Pitch & Voice", "Semitones and cents",            0xff7ee06a, 3 },
    { "deep",       "Deep Vox",    "Pitch & Voice", "Low pitch and formant",          0xffff4d4d, 3 },
    { "high",       "High Vox",    "Pitch & Voice", "High layer",                     0xffff7fd0, 3 },
    { "harmony",    "Harmony",     "Pitch & Voice", "Up to four voices in key",       0xffe27bff, 5 },
    { "glitch",     "Glitch",      "Creative FX",   "Sliced and shuffled",            0xff5ce1ff, 5 },
    { "half_time",  "Half-Time",   "Creative FX",   "Half speed, same length",        0xffd9a441, 5 },
    { "beat_stop",  "Beat Tape Stop", "Beat FX",    "Stops the beat only",            0xffff9a52, 4 },
    { "beat_drop",  "Silence Drop",   "Beat FX",    "Mutes the beat before the hit",  0xff8f99ad, 4 },
    { "filter",     "Filter Sweep",   "Mixing Tools", "Moving low or high pass",      0xff6aa8ff, 5 },
};
}
