# I Need My Space | VST3 2.1 preview

Stereo insert, native C++ engine, JUCE 8 framework. This folder contains
source and build scripts. The VST3 and JSFX have different plug-in IDs.
Keep JSFX installed for existing sessions. Make a session copy, bypass
the JSFX there, and transfer settings manually. Do not stack both by
accident. Both collaborators need the VST3 build for their platform.

## Build

A first build downloads JUCE 8.0.12 from the JUCE GitHub repository.
Install Git and CMake 3.22+ and use a short local folder path.

- Windows x64 requires Visual Studio 2022 Build Tools with Desktop
  development with C++ and a Windows SDK. Run Build-Windows.cmd.
- Mac requires Xcode and its command line tools. From Terminal in this
  directory run `bash Build-Mac.command`. The script requests Intel
  and Apple silicon slices and checks both. The signature is ad hoc.
  There is no Developer ID signature or Apple notarization.
- For CI, put this folder's contents in INMS at the repository root
  and build.yml at .github/workflows/inms-vst3.yml. The push trigger
  is limited to inms-vst3-build. No audio files or credentials required.

Local builds put the bundle in Output. Quit REAPER. Copy the whole
I Need My Space.vst3 bundle to the appropriate location.

- Windows — C:\Program Files\Common Files\VST3
- macOS — ~/Library/Audio/Plug-Ins/VST3

Relaunch and rescan VST3. Use a test session at low monitoring volume.
When macOS cannot verify a downloaded bundle, build locally from the
source. No system-wide security setting changes are needed.

## Using the plug-in

1. Put one stereo instance on each bus. Click the top-left label to
   rename it and the dot to cycle colors. Start with the four instrument
   presets in Track. Depth defaults to zero.
2. Assign one group to the song and another to any other open session.
   All instances of this VST3 module in the same process and group can
   see one another, including across project tabs. Separate sandbox
   processes and different computers cannot link. JSFX is independent.
3. Open Soundstage on any instance. In Place, drag horizontally to pan,
   up to push back, down to bring closer. Shift locks pan. Control locks
   depth. Select overlapping sources from the list, then click open
   space. The halos represent side energy, with brightness tied to level.
4. Depth reduces direct gain and treble and adds early stereo reflections.
   It does not adjust your track faders or reverb sends. Measure maps
   channel balance and RMS to positions. It cannot measure room distance.
5. Mix shows the input and output balance and side-power fraction.
   Frequency buttons change approximate meter bands only. These readings
   precede the host faders. Muted or suspended tracks can show old readings.
6. The slider strip targets the selection. Blend affects width, pan and
   depth. Trim is independent. Bypass restores the delayed input. Mono
   and Side affect the output. Return to Stereo before export. Start with
   automation in Trim/Read. Remote edits use host parameter gestures.
7. At 88.2 kHz latency is 3,072 samples (34.83 ms). Use for mixing.
   Verify timing, state recall, remote gestures and reopening a project
   between machines before relying on this build in a production session.

This preview is intended for host testing. Engine checks do not replace
testing in REAPER. The two operating systems use the same manufacturer
and plug-in identifiers. JUCE is retrieved separately. See its license
at https://github.com/juce-framework/JUCE/blob/8.0.12/LICENSE.md.
