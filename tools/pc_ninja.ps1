# da2-nx (2026-12-22): ninja on app/out/pc under tools/pc_env.bat's environment with tools/lowmem_ninja.ps1's memory guard.
#   powershell -File tools/pc_ninja.ps1 [-Jobs 8] [-Targets <file>] [-Log out/build_pc.log]
param([int]$Jobs = 8, [string]$Targets = "", [string]$Log = "out/build_pc.log", [string]$Dir = "app/out/pc", [double]$MinGB = 2.0, [double]$ResumeGB = 3.5)
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
& $env:ComSpec /d /c "tools\pc_env.bat && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item "env:$($Matches[1])" $Matches[2] } }
# Port 684's key, for the PC's shaders: this game draws hair and beards into the depth buffer with one vertex shader and in
# colour with another, both LESSEQUAL; without precise the driver's two positions differ in the last bit and patches go
# missing (docs/da2-notes.md, section 12). The Switch package has `invariant gl_Position` instead (port 100).
$env:RENUT_RECOMP_PRECISE_POS = "1"
# clos2-nx (2026-12-24): Git for Windows first. devkitPro's own git, first in this PC's PATH, keeps other file records than the git that made the index, so the
# build stamp's `git status` read all 24,372 files again on every build (over 5 minutes).
if (Test-Path 'C:\Program Files\Git\cmd\git.exe') { $env:PATH = "C:\Program Files\Git\cmd;$env:PATH" }
$extra = @{}; if ($Targets) { $extra.Targets = $Targets }
# The build files first, by CMake; then the build without its own generator run (tools/ninja_no_codegen.py).
& ninja -C $Dir build.ninja | Select-Object -Last 3
if ($LASTEXITCODE -ne 0) { Write-Output "configure failed"; exit 1 }
python tools/ninja_no_codegen.py $Dir
if ($LASTEXITCODE -ne 0) { exit 1 }
& "$PSScriptRoot\lowmem_ninja.ps1" -File build_nogen.ninja -Dir $Dir -Jobs $Jobs -Log $Log -MinGB $MinGB -ResumeGB $ResumeGB @extra
exit $LASTEXITCODE
