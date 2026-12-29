# Phenom Voice

Records your voice live in FL Studio, loops it, changes its character and turns it into wavetables you can play.
Windows VST3, 64-bit. Version 0.2.0.

## Install

1. Close FL Studio and run `Phenom-Voice-Setup.exe`. It is not code-signed, so Windows may show a blue
   "Windows protected your PC" box. Choose **More info**, then **Run anyway**.
2. In FL Studio open **Options > Manage plugins** and click **Find installed plugins**.

It installs beside Phenom Tables and Phenom Layers and does not change them.

## Set up in FL Studio

Phenom Voice is an **effect**, because FL Studio only sends a microphone to effects.

1. Open the Mixer and pick an empty insert track. At its top right, set the input to your mic.
2. In one of that track's effect slots, choose **Phenom Voice**.
3. Click the keys at the bottom of its window to hear the built-in voice. No MIDI keyboard is needed.

To play it from a MIDI keyboard or the Piano roll, add a **MIDI Out** channel in the Channel Rack and give it a port
number, such as 5. In Phenom Voice's window, open the gear menu's settings and set the MIDI **input port** to the same number.
Then select the MIDI Out channel and play.

## Use

- **Record:** press Record on a loop and sing. With the song stopped it starts at once. With the song playing it
  waits for the next bar. Press it again while the loop plays to add a layer, and use Undo to take that off.
- **Hear yourself** plays your live voice. It starts switched off to avoid feedback. Use headphones.
- **Timing:** if loops sound late, press **Measure** and hold the mic near your headphones or speaker. It plays
  six clicks and corrects for the delay.
- **Voice changer:** Pitch moves the voice by a fixed amount and Formant changes the size of the throat. Nothing is pulled to
  notes. Untick *Record the changed voice* to record clean and tick *Changer* on a loop to change it later.
- **Key and notes:** choose a key and scale, or click the twelve notes to make your own set. Wrong keys then play the
  nearest allowed note. The menu at the top right of each loop moves that whole loop to a note by one fixed step.
- **Your voice as a synth:** every loop becomes a wavetable as soon as it is recorded. Pick loop 1 to 4 and play.
  *Speak once* says the words at the speed you said them. Drag the two handles under a loop to use only part of it.
- **Use it elsewhere:** *Save wavetable* or *Drag wavetable out* gives a WAV that Phenom Tables and Serum can load.
  *Drag out* on a loop gives plain audio. Both are kept in `Documents\Phenom Voice Recordings`.
- **Movement:** drag an LFO, Voice level or any other chip onto a knob to move that knob.
- Loops are saved inside the FL Studio project. A loop can be up to 40 seconds long.

## Together with the other Phenom plugins

Click **Link** to play a part of the song in Phenom Chords, in time and without drawing notes. Its loops also appear as wavetables in Phenom Tables.

## Build

Windows build from Linux, with mingw-w64 (posix threads), CMake and Ninja:

    cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw.cmake && cmake --build build

JUCE stays at 7.0.12 because JUCE 8 dropped MinGW. `-DVOICE_TESTS=ON` adds `voice_test`.

## License

GPLv3 (see `LICENSE`), as required by the free version of JUCE. The Phenom Technology logo belongs to its owner and is
not covered by that license. The Barlow font is under the SIL Open Font License. Selling a closed-source version would
need a paid JUCE license.
