# clos2-nx (2026-12-22): a whole code pass: the generator, a copy of its output before the later steps (out\gen_raw: the memory
# predictor's RAW tree, docs/memory-predictor.md), tools/post_codegen.py, a copy of the result (out\gen_done: its GEN tree),
# then the checks that look for bypassed hooks and built callbacks. -FromRaw: the generator is left out and the saved raw
# tree put back (only lists changed since, nothing in app/overrides.toml or the generator).
# clos2-nx (2026-12-24): -FromStep N goes on in app\generated at post_codegen's step #N, after a step that stopped before it
# changed anything. Refuses to start while a build of this port compiles its own or the generated code: a compiler holds the
# generated headers open, and a pass that writes one then stops (inline_leaves.py at 03:14, 27 minutes in).
#   powershell -File tools/code_pass.ps1 [-FromRaw | -FromStep N]
param([switch]$FromRaw, [int]$FromStep = 0)
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$busy = Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^(clang|clang-cl|cc1plus|g\+\+|aarch64)' -and $_.CommandLine -match 'clos2-nx.app.(generated|src)' }
if ($busy) { throw "a build of this port is compiling: not starting" }
$gen = "app\generated"; $raw = "out\gen_raw"; $done = "out\gen_done"
function Copy-Tree($from, $to) {
    robocopy $from $to /MIR /MT:8 /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy $from -> $to failed ($LASTEXITCODE)" }
}
if ($FromStep) {
    $env:RENUT_POST_FROM = "$FromStep"
} elseif ($FromRaw) {
    if (-not (Test-Path "$raw\codegen.build.stamp") -and -not (Get-ChildItem $raw -Filter *.cpp -ErrorAction SilentlyContinue)) { throw "no saved raw tree" }
    Copy-Tree $raw $gen
} else {
    & powershell -NoProfile -ExecutionPolicy Bypass -File tools\codegen.ps1
    if ($LASTEXITCODE -ne 0) { throw "codegen failed" }
    Copy-Tree $gen $raw
}
if (-not $FromStep) { Write-Output "raw tree ready $(Get-Date -Format HH:mm:ss)" }
python tools/post_codegen.py *> out\post_codegen.log
if ($LASTEXITCODE -ne 0) { Get-Content out\post_codegen.log -Tail 15; throw "post_codegen failed" }
Copy-Tree $gen $done
Write-Output "post_codegen done $(Get-Date -Format HH:mm:ss)"
python tools/hook_bypass_check.py | Select-Object -Last 3
python tools/built_ptr_scan.py | Select-Object -Last 3
exit 0
