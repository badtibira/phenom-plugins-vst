# Phenom Tables

A wavetable synth for FL Studio on Windows (VST3, 64-bit). Version 0.3.0.

## Install

1. Close FL Studio and run `Phenom-Tables-Setup.exe`. It is not code-signed, so Windows may show a blue
   "Windows protected your PC" box. Choose **More info**, then **Run anyway**.
   To install by hand instead, copy the `Phenom Tables.vst3` folder into `C:\Program Files\Common Files\VST3`.
2. In FL Studio open **Options > Manage plugins** and click **Find installed plugins**.
   If you had the earlier version, called Tidefold, the installer replaces it. Projects and presets made with it still open.
3. Add **Phenom Tables** from the Channel Rack's **+** button. If it is not listed there, look in the
   Browser under **Plugin database > Installed > Generators > New**.

## Play

- **Wavetables:** click the table name to pick one or import a WAV, or drop a WAV on the display.
  WAVs made for Serum (2048 samples per wave) load as they are. Drag the display to change position.
- **Motion:** switch it on, under the oscillators, and both wavetables move by themselves with no automation.
  *Together* sweeps both the same way, *Opposite* sweeps them against each other, and *A to B* blends from one to
  the other and back. With Sync on it follows the song's tempo and position. Amount sets how far it goes.
- **Modulation:** drag any Env, LFO, Macro or other chip onto a knob. The colored dot beside the knob
  sets how far it moves. Right-click a knob to remove a connection or type a value. The Matrix tab lists all of them.
- **Draw an LFO:** double-click its display to add or remove points, drag points to move them, and drag
  between points to bend the line. Hold Alt to move without snapping.
- **Macro 1** is already connected to something useful in every built-in preset.
- Your own presets are saved in `Documents\Phenom Tables Presets`.

## Together with the other Phenom plugins

Click **Link** to play a part of the song in Phenom Chords, in time and without drawing notes. Loops from Phenom Voice and tones from Phenom Metal appear in the menu of each wavetable's name.

## Build

Windows build from Linux, with mingw-w64 (posix threads), CMake and Ninja:

    cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw.cmake && cmake --build build

JUCE stays at 7.0.12 because JUCE 8 dropped MinGW. With Visual Studio on Windows, run the same commands without the toolchain file.
`-DPHENOM_TESTS=ON` adds `phenom_test`, which checks every preset, tuning, aliasing and saved state.

## License

GPLv3 (see `LICENSE`), as required by the free version of JUCE. The Phenom Technology logo belongs to its owner and is not covered by that license. The Barlow font is under the SIL Open Font License.
Selling a closed-source version would need a paid JUCE license.
