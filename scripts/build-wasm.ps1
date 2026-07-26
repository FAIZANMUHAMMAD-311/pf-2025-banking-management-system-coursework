$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$Compiler = if ($env:CXX) { $env:CXX } else { "clang++" }

& $Compiler --target=wasm32 -nostdlib -O2 `
  -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables `
  -ffunction-sections -fdata-sections `
  "-Wl,--gc-sections" `
  "-Wl,-z,stack-size=65536" `
  "-Wl,--no-entry" `
  "-Wl,--export-memory" `
  "-Wl,--initial-memory=262144" `
  "-Wl,--max-memory=262144" `
  "-Wl,--strip-all" `
  "$Root/src/banking_wasm.cpp" `
  -o "$Root/public/banking.wasm"

Write-Host "Built public/banking.wasm"
