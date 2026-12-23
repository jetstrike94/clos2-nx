# Runs ninja on one build folder at low priority in slices: stops it (its own process only) when free commit memory falls under
# -MinGB, waits until -ResumeGB is free, goes on. usage: lowmem_ninja.ps1 -Dir <build> -Jobs N -Log <file> [-Targets <file>]
param([string]$Dir, [int]$Jobs = 2, [string]$Log, [string]$Targets = "", [double]$MinGB = 2.0, [double]$ResumeGB = 4.5, [string]$File = "")
$ninja = (Get-ChildItem 'C:\Program Files*\Microsoft Visual Studio\18\*\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe' | Select-Object -First 1).FullName
$env:DEVKITPRO = 'C:/devkitPro'
$env:PATH = "$(Split-Path $ninja)\..\CMake\bin;$env:PATH"
function Get-FreeGB { (Get-CimInstance Win32_OperatingSystem).FreeVirtualMemory / 1MB }
# clos2-nx (2026-12-24): ninja and everything it started. Stopping ninja alone left its compilers running (8 of them held 23 GB, 0.7 GB free), and
# ninja builds their objects again anyway: it has no record of them.
function Stop-Tree([int]$Id) {
  $all = Get-CimInstance Win32_Process | Select-Object ProcessId, ParentProcessId, CreationDate; $ids = @($Id); $next = @($Id)
  $born = ($all | Where-Object ProcessId -eq $Id).CreationDate  # a process older than ninja only has a reused parent id
  while ($next) { $next = @($all | Where-Object { $next -contains $_.ParentProcessId -and $ids -notcontains $_.ProcessId -and $_.CreationDate -ge $born } | ForEach-Object ProcessId); $ids += $next }
  foreach ($i in $ids) { Stop-Process -Id $i -Force -ErrorAction SilentlyContinue }
}
$names = if ($Targets) { (Get-Content $Targets) -join ' ' } else { '' }
Set-Content $Log "" -Encoding utf8
$from = if ($File) { "-f $File" } else { '' }  # clos2-nx: another build file of the folder
$n = 0
while ($true) {
  while ((Get-FreeGB) -lt $ResumeGB) { Start-Sleep -Seconds 10 }
  $n++; $part = "$Log.$n"
  $p = Start-Process $ninja -ArgumentList "-C `"$Dir`" $from -j $Jobs -k 5 $names" -PassThru -WindowStyle Hidden -RedirectStandardOutput $part -RedirectStandardError "$part.err"
  $null = $p.Handle; try { $p.PriorityClass = 'BelowNormal' } catch {}
  $paused = $false
  while (-not $p.HasExited) { Start-Sleep -Seconds 2; if ((Get-FreeGB) -lt $MinGB) { Stop-Tree $p.Id; $paused = $true; break } }
  if (-not $paused) { $p.WaitForExit(); Write-Output "ninja exit $($p.ExitCode) after $n slice(s) $(Get-Date -Format HH:mm:ss)"; Get-Content $part -Tail 2; Select-String -Path $part -Pattern 'error:|^FAILED' | Select-Object -First 15 | ForEach-Object { $_.Line }; exit $p.ExitCode }
  Write-Output "paused $(Get-Date -Format HH:mm:ss): low memory"; $Jobs = [math]::Max(1, [math]::Floor($Jobs * 0.6)); Write-Output "now $Jobs job(s)"  # clos2-nx: fewer after each pause
  if ($n -ge 40) { Write-Output "ninja exit: gave up after $n pauses"; exit 9 }; Start-Sleep -Seconds 10
}
