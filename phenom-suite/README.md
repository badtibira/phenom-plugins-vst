# Phenom plugins together

One installer for all of them: Phenom Tables, Layers, Voice, Chords, Metal and Metal Keys. Windows, 64-bit, VST3.

## Install

1. Close FL Studio and run `Phenom-Plugins-Setup.exe`. It is not code-signed, so Windows may show a blue box.
   Choose **More info**, then **Run anyway**. It updates the plugins you already have; saved projects still open.
2. In FL Studio open **Options > Manage plugins** and click **Find installed plugins**.

## Phenom Suite: everything in one window

1. In the Channel Rack add **Phenom Suite**. A song is ready at once: Phenom Chords writes it, Phenom Layers and
   Phenom Tables play along.
2. Switch FL Studio to **Song mode** and press play. Or press **Play** in the suite while FL Studio is stopped.
3. **Starting points** sets up a whole band in one click, such as Neon drive, Nu-metal band or Trap night.
   **New song** writes another song of the same type.

- **Rack** has one line per plugin: on or off, its sound, the part it plays, where its sound goes, level, pan, mute, solo.
- The other tabs are the plugins themselves, with everything they can do.
- **Goes to** sends a sound through Phenom Voice or Phenom Metal instead of straight to the mix.
- **Your keys** picks which plugins play when you play your keyboard. Phenom Layers does at first.
- **Macros**: move a knob in any plugin, go back to the Rack and click **Assign** under a macro. FL Studio can automate
  the macros, levels and switches.
- **Phenom Suite FX** is the same thing for a mixer track. Use it for your microphone or any sound: **Your input** goes
  through Phenom Voice, Phenom Metal, or straight to the mix. To hear your microphone, turn on **Hear yourself** in the
  Voice tab, and wear headphones.
- With Phenom Metal on, the suite reports a delay of 93 ms, which FL Studio makes up for in playback. It is only
  noticeable when you play live.

The suite uses the installed plugins, so updating them updates the suite. The separate plugins still work on their own.

## Updates

When a newer version is out, an **Update** button appears at the top of Phenom Suite. Click it and choose **Download it from
GitHub**. When the button says **Install**, save your song and click it. Close FL Studio when the installer asks, then click
Retry. Projects saved with an older version keep their sound.

The suite looks at the [releases on GitHub](https://github.com/badtibira/phenom-plugins-vst/releases) when its window
opens, at most every six hours. It only reads a small file with the newest version number, and sends nothing about you or your
projects. It downloads nothing until you ask, and checks that the file arrived unchanged before running it. To check by
hand, or to turn the automatic check off, click the version number at the top right.

It also looks in the folder you last ran the installer from, so a newer `Phenom-Plugins-Setup.exe` with its `version.txt`
works without the internet.

## A song with the separate plugins

1. In the Channel Rack add **Phenom Chords**, **Phenom Layers**, **Phenom Tables** and **Phenom Metal Keys**.
2. In Phenom Chords press **New song** until you like one.
3. In Phenom Chords click **Link**, then **Share the parts out for me**.
4. Press play in FL Studio. The other plugins now play the song's parts with their own sounds, in time with it.

You don't need to draw notes or route MIDI. Change a chord, or press New song, and everyone follows.

## The Link button

Every Phenom plugin has one.

- **In Layers, Tables, Voice, Metal and Metal Keys** it picks what the plugin plays: chords, runs, held chords
  (good for pads), chord roots (good for guitars and basses), bass, melody, or everything.
- **Instead of Phenom Chords' own sound**: Phenom Chords goes quiet on the part you took. Turn it off to hear both.
- **Use its key and scale** (Voice and Metal): their key follows the song.
- **In Phenom Chords** it lists every linked plugin, so you can hand out parts from one place.

## Your voice as a wavetable

Record a loop in Phenom Voice. In Phenom Tables click a wavetable's name and choose it under **From your other
Phenom plugins**. If you record the loop again, Phenom Tables changes with it. In Phenom Metal, **Link > Send this tone to
Phenom Tables** does the same for a guitar tone.

## Metalize a drum loop or voice in the song's chords

Put Phenom Metal on a mixer track and set **Link** to **Chord roots**. Your sound sets the rhythm, and the song sets
the chords.

## If something is silent

- **Link: no song** means Phenom Chords is not in the project.
- **Link: asleep** means FL Studio has stopped running the plugin. Open the plugin's wrapper settings (the icon at the
  top left of its window), go to the **Processing** tab and turn off **Allow smart disable**.
- In Phenom Chords, **Plays with FL Studio** must be on.

## Building the suite

`cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw.cmake .` makes both suite plugins; JUCE 7.0.12 is downloaded unless
`JUCE_DIR` points to a copy. `../build-all.sh` builds everything. The suite loads the other plugins from the
folder it is in. `-DSUITE_TESTS=ON` adds `suite_test`; put it three folders below the plugins, for example
`plugins/t/a/b/suite_test`. The plugins must all be built from the same `Link.h`.

For a release, raise the version in `CMakeLists.txt`, build, run `installer.nsi` with the same version, and write `version.txt`:
the version, the SHA-256 of the installer, and one line about what is new. Tag the GitHub release `v` plus the version and attach
both files under the same names.
