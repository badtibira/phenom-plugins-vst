# Phenom Link

Shared by all Phenom plugins: `Link.h` and `Link.cpp`. This folder holds the master copy. After a change, copy both files to the
`src/` folder of every plugin and rebuild all of them.

- Phenom Chords puts its whole song in a named block of shared memory. Each follower works out from FL Studio's own song
  position what to play, so the order in which the plugins run does not matter. It also works for bridged plugins.
- Wavetables travel through the same memory. Phenom Tables keeps a copy in the project.
- What is linked is saved with the project, never in presets.
- The memory layout must match between plugins. Any change to it needs a new `layoutVersion`; plugins with different
  versions ignore each other. The order of `Follow` and `Kind` is saved or shared: only append.

`test/` loads the finished plugins side by side in a small host: `link_test <folder of .vst3> <sync|state|tables|free|bridge|demo>`.

Phenom Suite loads the plugins in a group of its own (`newGroup`, `setGroup`) and steers them with `command`: `preset:<name>`, `next` and
`previous` everywhere; `new`, `play` and `undo` in Phenom Chords; `wired` and `unwired` in Phenom Voice (a synth instead of a microphone
is its input, so it is always heard). Layout version 2 added the groups and commands: plugins from before 29 December 2026 don't link with newer ones.
