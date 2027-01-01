[CmdletBinding()]
param([switch]$Clean,[switch]$Check,[switch]$Probe)
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
  $compiler=(Get-Command g++.exe).Source
  $windres=(Get-Command windres.exe).Source
  New-Item -ItemType Directory -Path build,bin -Force | Out-Null
  $objects=@()
  $header=(Get-ChildItem src/*.hpp,assets/version.h | Sort-Object LastWriteTime -Descending | Select-Object -First 1).LastWriteTime
  foreach($file in Get-ChildItem src/*.cpp) {
    $obj="build/$($file.BaseName).o"
    $objects+=$obj
    if(-not $Clean -and (Test-Path $obj)){
      $stamp=(Get-Item $obj).LastWriteTime
      if($stamp -gt $header -and $stamp -gt $file.LastWriteTime){continue}
    }
    Write-Host "Compiling $($file.Name)"
    & $compiler -std=c++20 -Os -finput-charset=UTF-8 -c $file.FullName -o $obj
    if($LASTEXITCODE){throw "Could not compile $($file.Name)"}
  }
  if(Test-Path assets/Cove.rc){
    & $windres -I assets -i assets/Cove.rc -o build/icon.o
    if($LASTEXITCODE){throw 'Resource compilation failed'}
    $objects+='build/icon.o'
  }
  $libs=@('-lruntimeobject','-lshcore','-lwindowscodecs','-ld2d1','-ldwrite','-ldwmapi','-lwinhttp','-lole32','-loleaut32','-luuid','-lshlwapi','-lgdi32','-lshell32','-luser32','-lbthprops','-liphlpapi','-lwtsapi32','-lrasapi32','-lsetupapi','-lpsapi')
  & $compiler -static -s -municode -mwindows -o build/Cove.exe $objects $libs
  if($LASTEXITCODE){throw 'Link failed'}
  if($Check){
    $run=Start-Process -FilePath "$PSScriptRoot\build\Cove.exe" -WorkingDirectory "$PSScriptRoot\build" -ArgumentList '--check' -WindowStyle Hidden -PassThru
    if(-not $run.WaitForExit(16000)){$run.Kill();throw 'Timed out after 16 seconds'}
    $run.Refresh()
    if(Test-Path build/cove-check.txt){Get-Content build/cove-check.txt}
    if($run.ExitCode){throw "Checks failed with $($run.ExitCode)"}
  }
  if($Probe){
    & $compiler -std=c++20 -Os -static -s tests/media-probe.cpp build/media.o -o build/media-probe.exe $libs
    if($LASTEXITCODE){throw 'Probe compile failed'}
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/fixture.ps1
    if($LASTEXITCODE){throw 'Media fixture failed'}
  }
  Copy-Item -LiteralPath assets/fonts/OFL.txt -Destination bin/Inter-license.txt -Force
  Copy-Item -LiteralPath build/Cove.exe -Destination bin/Cove.exe -Force
  Write-Host "Built $PSScriptRoot\bin\Cove.exe"
} finally {
  Pop-Location
}
