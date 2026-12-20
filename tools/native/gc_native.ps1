# On the Windows PC: compiles library_test.cpp and runs it in the logged-in desktop session (a program started straight from SSH has no window).
param([string]$Root = (Resolve-Path "$PSScriptRoot\..\..").Path, [string]$Work = 'C:\gmx\gmgameplayclips\native', [string]$Task = 'gmx_gmgameplayclips_native', [switch]$Symbols)
# -Symbols: builds the library once more with names and line numbers, for the report after a crash
Remove-Item -Recurse -Force $Work -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$Work\out" | Out-Null
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
Set-Content -Encoding ascii "$Work\build.cmd" "@echo off`r`ncall `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul`r`ncd /d $Work`r`ncl /nologo /std:c++20 /O2 /EHsc /MT `"$Root\tools\native\library_test.cpp`" /Fe:library_test.exe"
cmd /c "$Work\build.cmd" | Select-String 'error' | Select-Object -First 20
if (-not (Test-Path "$Work\library_test.exe")) { 'NOT COMPILED'; exit 1 }
if ($Symbols)
{
    $env:CL = '/Zi'; $env:LINK = '/DEBUG'
    Remove-Item -Recurse -Force "$Root\source\GMGameplayClips_gml\extensions\GMGameplayClips\source\out" -ErrorAction SilentlyContinue
    & "$Root\tools\windows\gc_build.ps1" -Root $Root | Select-String 'error'
    Get-ChildItem -Recurse "$Root\source\GMGameplayClips_gml\extensions\GMGameplayClips\source\out" -Filter GMGameplayClips.pdb | Copy-Item -Destination $Work
}
Copy-Item "$Root\source\GMGameplayClips_gml\extensions\GMGameplayClips\GMGameplayClips.dll" $Work
Set-Content -Encoding ascii "$Work\task.cmd" "@echo off`r`ncd /d $Work`r`nlibrary_test.exe out GMGameplayClips.dll`r`necho %errorlevel% > done.txt"
schtasks /Create /TN $Task /TR "$Work\task.cmd" /SC ONCE /ST 00:00 /RU $env:USERNAME /IT /F | Out-Null
schtasks /Run /TN $Task | Out-Null
$t0 = Get-Date
while (-not (Test-Path "$Work\done.txt") -and ((Get-Date) - $t0).TotalSeconds -lt 200) { Start-Sleep -Seconds 2 }
schtasks /Delete /TN $Task /F | Out-Null
if (Test-Path "$Work\done.txt") { "exit code $(Get-Content "$Work\done.txt")" } else { 'TIMEOUT'; Get-Process library_test -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Work*" } | Stop-Process -Force }
