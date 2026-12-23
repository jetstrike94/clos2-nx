# da2-nx (2026-12-22): the Switch build (tools/build_switch.bat's configuration) with tools/lowmem_ninja.ps1's memory guard
# (the generated code is made by hand, post-codegen steps and all).
#   powershell -File tools/switch_ninja.ps1 [-Jobs 9] [-Dir app/out/switch] [-Extra "-DBANJO_PGO=..."] [-Log out/build_switch.log]
param([int]$Jobs = 9, [string]$Dir = "app/out/switch", [string]$Extra = "", [string]$Targets = "",
      [string]$Log = "out/build_switch.log", [double]$MinGB = 2.0, [double]$ResumeGB = 3.5)
$root = (Split-Path -Parent $PSScriptRoot)
Set-Location $root
$slash = $root -replace '\\', '/'
$vs = @('C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools', 'C:\Program Files\Microsoft Visual Studio\18\Community') |
  Where-Object { Test-Path "$_\VC\Auxiliary\Build\vcvars64.bat" } | Select-Object -First 1
$python = (Get-Command python).Source -replace '\\', '/'
$env:DEVKITPRO = 'C:/devkitPro'
$env:PATH = "$(Split-Path $python);$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;$env:PATH"
# clos2-nx (2026-12-24): Git for Windows first. devkitPro's own git, first in this PC's PATH, keeps other file records than the git that made the index, so the
# build stamp's `git status` read all 24,372 files again on every build (over 5 minutes).
if (Test-Path 'C:\Program Files\Git\cmd\git.exe') { $env:PATH = "C:\Program Files\Git\cmd;$env:PATH" }
if (-not (Test-Path "$Dir\CMakeCache.txt") -or $Extra) {
  $options = @('-S', "$slash/app", '-B', "$slash/$Dir", '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
    "-DCMAKE_TOOLCHAIN_FILE=$slash/tools/switch/cmake/switch-devkitA64.cmake", "-DREXSDK_DIR=$slash/sdk",
    "-DPYTHON_EXECUTABLE=$python", "-DPython3_EXECUTABLE=$python", '-DREX_SWITCH_OPUS=OFF')
  if ($Extra) { $options += ($Extra -split ' +') }
  $ErrorActionPreference = 'Continue'
  & cmake @options *> "$Log.configure"
  if ($LASTEXITCODE -ne 0) { Write-Output "configure failed: $Log.configure"; Get-Content "$Log.configure" -Tail 25; exit 1 }
}
& ninja -C $Dir build.ninja | Select-Object -Last 2
if ($LASTEXITCODE -ne 0) { Write-Output "ninja's own configure failed"; exit 1 }
# The Switch configuration has no rule that runs the code generator (no rexglue.exe is built for the host); if it ever has one, stop.
if (Select-String -Path "$Dir\build.ninja" -Pattern 'rexglue\.exe" codegen' -Quiet) { Write-Output 'the build would run the generator: see tools/ninja_no_codegen.py'; exit 1 }
$more = @{}; if ($Targets) { $more.Targets = $Targets }
& "$PSScriptRoot\lowmem_ninja.ps1" -Dir $Dir -Jobs $Jobs -Log $Log -MinGB $MinGB -ResumeGB $ResumeGB @more
exit $LASTEXITCODE
