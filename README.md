# Phenom plugins

VST3 plugins for FL Studio on 64-bit Windows, by Phenom Technology. They work on their own, linked together in one
project, or all in one window as Phenom Suite.

![Phenom Suite](phenom-suite/screenshot.png)

| Folder | What it is |
| --- | --- |
| [phenom-suite](phenom-suite) | All the plugins in one window, as an instrument and a mixer effect. Also the installer for everything. |
| [phenom-tables](phenom-tables) | Wavetable synth |
| [phenom-layers](phenom-layers) | Four-layer synth with recorded instruments |
| [phenom-voice](phenom-voice) | Records and loops your voice, changes its character, turns it into wavetables |
| [phenom-chords](phenom-chords) | Turns the notes you pick into a random chord song |
| [phenom-metal](phenom-metal) | Turns any sound into nu-metal chords, as a mixer effect and an instrument |
| [phenom-link](phenom-link) | The code that lets the plugins play together. Every plugin has the same copy in `src/`. |

How to install and use them: [phenom-suite/README.md](phenom-suite/README.md).

## Build

On Linux with CMake, Ninja and mingw-w64 (posix threads), `./build-all.sh` builds the Windows plugins into `build/plugins`.
Built plugins and installers are not kept in this repository. Release steps are at the end of the suite's README.

## License

GPLv3 (see `LICENSE`), as required by the free version of JUCE. The Phenom Technology logo is not covered by that license.
The recorded instruments are credited in [CREDITS.txt](phenom-suite/CREDITS.txt), and the Barlow font is under the SIL Open
Font License.
