# Phenom Metal

Turns any sound into nu-metal: drop-tuned chords, a distorted version of the sound itself, and a bass underneath.
Windows VST3, 64-bit. Version 0.2.0. The installer adds two plugins that share one window:

- **Phenom Metal** is a mixer effect. It listens to whatever is on the track and metalizes it.
- **Phenom Metal Keys** is an instrument. It plays the same chords straight from a MIDI keyboard or the Piano roll.

## Install

1. Close FL Studio and run `Phenom-Metal-Setup.exe`. It is not code-signed, so Windows may show a blue
   "Windows protected your PC" box. Choose **More info**, then **Run anyway**.
2. In FL Studio open **Options > Manage plugins** and click **Find installed plugins**.

## Metalize a sound

1. Send the sound to a mixer track and add **Phenom Metal** in one of that track's effect slots.
2. Play. The window shows what goes in, the chord it chose on the neck, and what comes out.
3. Choose how the rhythm works:
   - **Follow**: every hit of your sound becomes a chord. Quick hits become chugs, long ones ring.
   - **Riff while I play**: the sixteen steps play on your notes for as long as there is sound.
   - **Riff always**: the riff runs whenever the song runs.

It finds the root of single notes and of chords. Drums have no clear note, so they play the last note heard, or the Key.
Sound is delayed by 93 ms so each chord can start on the right note, and FL Studio's delay compensation lines it up again.
Turn on **Live** while playing or singing into it: there is no delay, but a chord may slide into its note.

## Controls

- **Riff**: pick a hit, then click or drag across the steps. Click the same hit again for a rest. Drag the numbers for the note.
- **Chords**: chord type, tuning, palm mute, ring, pick, strum. **Creep** adds high clashing notes.
- **Wave**: your own sound, moved onto the chord and sent through the amp. **Rip** folds it until it tears.
- **Keep it**: *Drag riff out* gives the last 1 to 8 bars as audio, cut on the bar lines. *Drag wavetable out* gives
  the tone as a wavetable for Phenom Tables or Serum. Both are kept in `Documents\Phenom Metal Recordings`.
- **Key and scale**: chords and riff steps stay on the lit notes.
- On the keys, soft notes chug and hard notes ring. The chord *Keys I hold* plays the shape you hold.

## Together with the other Phenom plugins

Click **Link** to play a part of the song in Phenom Chords, in time and without drawing notes. On a mixer track, **Chord roots** lets your sound set the rhythm while the song sets the chords.

## Build

Windows build from Linux, with mingw-w64 (posix threads), CMake and Ninja:

    cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw.cmake && cmake --build build

JUCE stays at 7.0.12 because JUCE 8 dropped MinGW. `-DMETAL_TESTS=ON` adds `metal_test`
(`notes`, `sound`, `riff`, `state`, `presets`, `shot`). `src/Entry.cpp` decides effect or instrument.

## License

GPLv3 (see `LICENSE`), as required by the free version of JUCE. The Phenom Technology logo belongs to its owner and is
not covered by that license. The Barlow font is under the SIL Open Font License. Selling a closed-source version would
need a paid JUCE license. All sounds are calculated; there are no samples or recordings of any band.
