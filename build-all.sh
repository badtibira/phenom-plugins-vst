#!/bin/bash
# Builds the Windows plugins from Linux: ./build-all.sh [tables layers voice chords metal suite]
# Needs cmake, ninja and mingw-w64 (posix threads). JUCE 7.0.12 is downloaded once into build/.
# The finished .vst3 folders end up in build/plugins, where the installer script expects them.
set -e
cd "$(dirname "$0")"
root=$PWD
[ $# -gt 0 ] || set -- tables layers voice chords metal suite
juce=${JUCE_DIR:-$root/build/JUCE}
[ -d "$juce" ] || git clone -q --depth 1 -b 7.0.12 https://github.com/juce-framework/JUCE "$juce"
mkdir -p build/plugins
for p in "$@"; do
  cmake -S "phenom-$p" -B "build/$p" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$root/phenom-$p/mingw.cmake" -DJUCE_DIR="$juce"
  cmake --build "build/$p"
  find "build/$p" -type d -name '*.vst3' -prune -exec cp -r {} build/plugins/ \;
done
ls build/plugins
