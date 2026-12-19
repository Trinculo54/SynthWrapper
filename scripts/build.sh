#!/usr/bin/env bash
# Builds build/SynthWrapper.dll and build/synth_test.exe with llvm-mingw, and lays dist/ out as the release zip.
# x86_64-w64-mingw32-clang++ is taken from PATH, or from $LLVM_MINGW/bin.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
if [ -n "${LLVM_MINGW:-}" ]; then PATH="$LLVM_MINGW/bin:$PATH"; fi
cxx=x86_64-w64-mingw32-clang++

mkdir -p "$root/build"
"$cxx" -std=c++20 -O2 -shared -static -fms-extensions -Wall -I"$root/include" \
    "$root/src/synth_wrapper.cpp" -o "$root/build/SynthWrapper.dll" -s
"$cxx" -std=c++20 -O2 -static -Wall "$root/test/synth_test.cpp" -o "$root/build/synth_test.exe"

rm -rf "$root/dist"
mkdir -p "$root/dist/fh2-mods/SynthWrapper"
cp "$root/build/SynthWrapper.dll" "$root/dist/fh2-mods/"
# text files as Windows text
sed 's/$/\r/' "$root/ini/SynthWrapper.ini" > "$root/dist/fh2-mods/SynthWrapper/SynthWrapper.ini"
sed 's/$/\r/' "$root/scripts/dist-readme.txt" > "$root/dist/README.txt"
sed 's/$/\r/' "$root/LICENSE" > "$root/dist/LICENSE.txt"
# the scripts that make a car's sound, one folder above the DLL's: the FH2 Car Converter looks for them in
# <the DLL's folder>\..\tools
mkdir -p "$root/dist/tools"
cp "$root/tools/fh6_grains_to_fh2.py" "$root/tools/make_manifest.py" "$root/dist/tools/"
ls -l "$root/build" "$root/dist" "$root/dist/fh2-mods" "$root/dist/tools"
