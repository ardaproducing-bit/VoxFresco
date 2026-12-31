# VoxFresco plan

## 1. What the references do

**Video 1 is ToneDraw.** Vocal waveform in the middle; pick an effect from a strip below it, drag
across a word, and the region takes that effect's colour. A right-hand inspector shows only the
selected effect (pitch dial for Demon, note length for Stutter and Throw). Draw / erase / cut tools,
loop, snap, undo, an overview bar, and "To DAW" drag-out. A reverse swell is drawn as a fading
lead-in *before* the word.

**Video 2 is VoxPaint** (in FL Studio with an acapella and instrumental). Effects are large coloured
chips with a use count; the waveform itself is recoloured where painted; knobs for the chosen effect
sit underneath. Capture, Play, Solo / With song, then Drag out drops one WAV per effect onto new
playlist tracks, already lined up.

**Product pages.** ToneDraw: VST3/AU, real time from the DAW transport, 8 effects, beat track,
multi-track switching, presets, full bounce. VoxPaint: capture up to 3 minutes, 10 effects, one WAV
per effect, leaves the original alone.

**What we take:** paint-on-the-word as the only core gesture; colour = effect; one inspector;
tails and lead-ins visible; aligned stems. **Where we can do better:** an explicit layer list with
order, solo and mute; separate vocal and beat lanes; per-region editing of stacked effects.

## 2. Architecture

    Source/
      Engine/   AudioClip, AudioEngine (playback, capture)        [phase 1]
                RenderEngine, LayerMixer                          [phase 2-3]
                BeatEngine [4]   ExportManager [6]
      Model/    Project, Region, Layer, undo (juce::ValueTree)    [2]
      DSP/      one processor per effect, no UI code              [3, 5]
      Effects/  EffectRegistry: id, colour, parameters            [1, grows]
      UI/       WaveformView, Theme [1]; PaintLayer, Inspector, LayerList [2]
      Presets/  PresetManager [6]
      PluginProcessor, PluginEditor

**Key decision: render regions in the background, mix them in real time.** Reverse, backverb and the
riser need audio that has not happened yet, so they cannot run on a live input. When a region or knob
changes, a worker thread renders that region (with its tail) from the untouched clip. The audio thread
only mixes finished buffers at the DAW's position, with short crossfades. This gives zero latency,
low and steady CPU, and exports identical to what you heard.

Costs: a knob change is heard after a short re-render; the vocal must be captured or loaded before
painting; if you edit the vocal in the DAW you capture again.

    DAW input ----> dry mask (ducked where an effect replaces the word) --+--> master --> out
    clip --> worker: inserts in layer order --> sends and tails ---------+

Threads: audio (no allocation, no locks that wait), message (UI and model), worker (decode, render,
export). Buffers are handed over by pointer swap and freed off the audio thread.

Automation: DAWs need a fixed parameter list, so automatable controls will be global and per-effect
levels (dry/wet, throw level and so on), not the knobs of each individual painted region.

## 3. Layout

    +--------------------------------------------------------------------------+
    | Logo | presets | undo redo A/B | capture play | BPM sig | wet out CPU    |
    +---------+--------------------------------------------------+-------------+
    | Effect  | tools: brush erase split | snap | zoom          | Layers      |
    | library | ruler / beat grid                               | on/solo     |
    | (by     | VOCAL waveform + painted regions                | order       |
    |  group) | BEAT waveform + painted regions                 | level       |
    +---------+--------------------------------------------------+-------------+
    | Inspector: only the selected effect's controls | region mix, level       |
    +--------------------------------------------------------------------------+

Phase 1 shows only controls that work. The rest appear with their phase.

## 4. DSP approach

| Effect | Method |
|---|---|
| Tape stop / start | Variable-rate read with a shaped speed curve, interpolated |
| Stutter, chop, glitch | Tempo-synced slice playback with few-ms crossfades |
| Reverse, backverb | Reverse the source; for backverb: reverse, reverb, reverse, end on the word |
| Delay throw | Filtered feedback delay, ping-pong, tail rendered past the region |
| Plate, room, hall, freeze, shimmer | Feedback delay network; shimmer adds pitch shift in the loop |
| Riser | Reverb with size, wet and filter ramped over a tempo-synced length |
| Pitch, deep, high, formant | Signalsmith Stretch (MIT), to be judged by ear against alternatives |
| Harmony | Monophonic pitch tracking (YIN), snap to key and scale, shift each voice |
| Doubler | Short modulated delays with small detune, panned |
| Phone, dirt, lo-fi | Band-pass, oversampled waveshaping, bit and rate reduction |
| Chorus, flanger, phaser, sweep | Modulated delay, all-pass and state-variable filters |

## 5. Hard parts and limits

- **Formants and large pitch shifts** are where cheap plugins sound cheap. Budget listening time.
- **Harmony** can track one voice only, and will stumble on breaths, rasp and heavy tuning tails.
- **Beat inside a vocal-track plugin** would pass through the rest of that channel's chain. To keep
  "vocal FX never touch the beat" true, the beat needs its own output bus, or preview-only playback.
- **Tempo changes:** the grid assumes one tempo. A tempo map can only be learned during capture.
- **BPM detection** is often off by half or double; it needs a manual override.
- **Drag-out** behaves differently per DAW and per OS; each one has to be tried.
- **Multi-track switching** between plugin instances fails in hosts that sandbox each plugin.
- **Release:** macOS needs signing and notarisation (paid Apple developer account); Windows installers
  should be code-signed. AU can only be built and validated on a Mac.
- **Preset names:** avoid artist names such as "Travis Style" in a product you sell; "Cactus Throw"
  or similar is safer. "VoxFresco" itself has not been trademark-checked.
- Phase 1 specifically: playback of a file at a higher rate than the session uses interpolation
  without an anti-alias filter (fine for preview; fix before effect rendering). A loaded file is
  placed at timeline 0 (draggable offset comes in phase 2).

## 6. Roadmap (a phase is done when its check passes)

| Phase | Builds | Done when |
|---|---|---|
| 1 Foundation | skeleton, UI, waveform, load, capture, preview, state | tests + pluginval (done on Linux), then your DAW |
| 2 Painting | brush, erase, move, resize, duplicate, snap, layers, undo, clip offset | every edit undoes and survives project reload |
| 3 Vocal DSP | render engine; tape, stutter, chop, reverse, backverb, throw, reverb, doubler, pitch, deep, high, phone, dirt | each effect null-tests to dry at 0 mix, no clicks at edges |
| 4 Beat | second lane, mute/solo/level, BPM detect, beat effects | vocal edits leave the beat bit-identical and vice versa |
| 5 Advanced | riser, harmony, creative FX, automation | automation plays back the same twice |
| 6 Delivery | WAV stems (24/32f), full bounce, drag-out, presets, A/B, multi-track | stems sum to the full bounce and line up in the DAW |
| 7 Release | profiling, DAW matrix, transient snap, polish, installers | checklist passes in all six DAWs |
