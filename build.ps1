param([string]$LlvmMingw = "$env:USERPROFILE\llvm-mingw-20260922\llvm-mingw-20260922-ucrt-x86_64")
# Builds build\SynthWrapper.dll and build\synth_test.exe with llvm-mingw.
$ErrorActionPreference = "Stop"
$env:PATH = "$LlvmMingw\bin;" + $env:PATH
$root = $PSScriptRoot
New-Item -ItemType Directory -Force "$root\build" | Out-Null
& x86_64-w64-mingw32-clang++ -std=c++20 -O2 -shared -static -fms-extensions -Wall -I"$root\include" `
    "$root\src\synth_wrapper.cpp" -o "$root\build\SynthWrapper.dll" -s
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& x86_64-w64-mingw32-clang++ -std=c++20 -O2 -static -Wall "$root\test\synth_test.cpp" -o "$root\build\synth_test.exe"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Get-ChildItem "$root\build" | Select-Object Name, Length
