# VoxFresco (working name) - Phase 1

A vocal and beat effect painting plugin. Phase 1 is the foundation: **there are no effects yet.**

## Works now
- Load WAV, AIFF, FLAC, Ogg or MP3 (button or drag and drop). The source file is only read.
- Capture up to 5 minutes from the track, locked to the DAW timeline.
- Waveform with bar/beat grid, zoom, scroll, playhead, click to seek, preview playback.
- Captured or loaded audio is saved inside the DAW project (24-bit FLAC).
- Output level (automatable), tempo and time signature from the DAW, CPU meter, resizable window.

Keys (when the DAW passes them on): Space play/stop, Home start, + / - zoom, F fit.
Ctrl/Cmd + wheel zooms at the pointer.

## Build
Needs CMake 3.22+ and Visual Studio 2022 (Windows) or Xcode (macOS).

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

Plugins appear in `build/VoxFresco_artefacts/Release/`. Copy them to:
- Windows VST3: `C:\Program Files\Common Files\VST3\`
- macOS VST3: `~/Library/Audio/Plug-Ins/VST3/`
- macOS AU: `~/Library/Audio/Plug-Ins/Components/`

Linux (used for development) also needs: libasound2-dev libfreetype-dev libfontconfig1-dev
libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libxi-dev.

No computer of your own set up? Push this folder to GitHub and `.github/workflows/build.yml`
builds Windows and macOS versions you can download. That workflow has not been run yet.

## Verified so far (Linux x86_64 only)
- `EngineTests`: 5159 checks, 0 failures.
- pluginval, strictness 10, on the VST3: passed.
- **Not yet tested:** Windows, macOS, AU, or any real DAW.

## Licences
JUCE 9 (AGPLv3 or a commercial JUCE licence: pick one before you distribute or sell).
VST3 SDK (MIT). Barlow font (OFL, see assets/OFL.txt).
