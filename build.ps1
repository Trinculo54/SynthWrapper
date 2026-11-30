param([string]$LlvmMingw = $env:LLVM_MINGW)
# Builds build\SynthWrapper.dll and build\synth_test.exe with llvm-mingw: x86_64-w64-mingw32-clang++ from PATH, or
# from -LlvmMingw <its folder> (or the LLVM_MINGW environment variable). scripts/build.sh also lays out the release zip.
$ErrorActionPreference = "Stop"
if ($LlvmMingw) { $env:PATH = "$LlvmMingw\bin;" + $env:PATH }
$root = $PSScriptRoot
New-Item -ItemType Directory -Force "$root\build" | Out-Null
& x86_64-w64-mingw32-clang++ -std=c++20 -O2 -shared -static -fms-extensions -Wall -I"$root\include" `
    "$root\src\synth_wrapper.cpp" -o "$root\build\SynthWrapper.dll" -s
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& x86_64-w64-mingw32-clang++ -std=c++20 -O2 -static -Wall "$root\test\synth_test.cpp" -o "$root\build\synth_test.exe"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Get-ChildItem "$root\build" | Select-Object Name, Length
