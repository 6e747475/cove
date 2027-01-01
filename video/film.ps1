# Builds and renders the product film (ad.cpp), or with -Demo the longer walkthrough (film.cpp).
# -Vertical films it standing up, 9:16, with its own framing. -Tall is the short side: 720, 1080 or 2160.
# -Stills 0.5 saves a picture every half second instead of a video.
# The app's source is copied and only the copy is changed: its clock is
# driven frame by frame, and the self-test starts the film instead.
param([switch]$Demo,[switch]$Vertical,[switch]$Sheet,[double]$Stills=0,[double]$Begin=0,[double]$Until=999,[int]$Tall=1080,[int]$Exposures=24)
$ErrorActionPreference='Stop'
$name=$(if($Demo){'film'}else{'ad'}); $here=$PSScriptRoot; $work="$here\build"
New-Item -ItemType Directory "$work\src","$work\assets","$work\shots" -Force | Out-Null
$utf8=New-Object Text.UTF8Encoding $false
function Swap($text,$from,$to){ if(-not $text.Contains($from)){throw "Not found in the source: $from"}; $text.Replace($from,$to) }
foreach($f in Get-ChildItem "$here\..\src" -File){
  $t=[IO.File]::ReadAllText($f.FullName)
  if($f.Name -eq 'platform.hpp'){ $t=[regex]::Replace($t,'inline double nowMs\(\)\{.*?\}\r?\n',"extern double filmClock;inline double nowMs(){return filmClock;}`n") }
  if($f.Name -eq 'main.cpp'){ $t=Swap $t 'static void check(){' "void film();`nstatic void check(){film();exitCove();return;" }
  if($f.Name -eq 'scenes.cpp'){ $t=Swap $t 'if(testing)level=' 'if(false)level='; $t=Swap $t '(testing?1:1-std::exp' '(false?1:1-std::exp'; $t=Swap $t '(testing||ui.reduce?1250:now)' '(ui.reduce?1250:now)'; $t=Swap $t '!ui.reduce&&!testing' '!ui.reduce'; $t=Swap $t 'sink->AddBezier(BezierSegment(place(p1),place(q1),place(between(q1,q2,t))));break;' 'sink->AddBezier(BezierSegment(place(p1),place(q1),place(between(q1,q2,t))));penTip=place(between(q1,q2,t));break;'; $t=Swap $t 'void greeting(float cx,float cy,float t){' "extern D2D1_POINT_2F penTip;`nvoid greeting(float cx,float cy,float t){" }
  $to="$work\src\$($f.Name)"; if(-not (Test-Path $to) -or [IO.File]::ReadAllText($to) -ne $t){ [IO.File]::WriteAllText($to,$t,$utf8) }
}
Copy-Item "$here\..\assets\*" "$work\assets" -Recurse -Force
$gcc=(Get-Command g++.exe).Source; $header=(Get-ChildItem "$work\src\*.hpp","$here\kit.hpp" | Sort-Object LastWriteTime | Select-Object -Last 1).LastWriteTime
$jobs=@(); $all=@(Get-ChildItem "$work\src\*.cpp") + (Get-Item "$here\$name.cpp")
foreach($f in $all){
  $o="$work\$($f.BaseName).o"; if($f.Extension -eq '.cpp' -and $f.BaseName -eq 'ad' -and (Test-Path $o) -and (Get-Item "$here\shots.hpp","$here\upright.hpp" | Sort-Object LastWriteTime | Select-Object -Last 1).LastWriteTime -gt (Get-Item $o).LastWriteTime){Remove-Item $o}
  if((Test-Path $o) -and (Get-Item $o).LastWriteTime -gt $f.LastWriteTime -and (Get-Item $o).LastWriteTime -gt $header){continue}
  while(@($jobs | Where-Object {-not $_.HasExited}).Count -ge 8){Start-Sleep -Milliseconds 100}
  $p=Start-Process $gcc "-std=c++20 -O2 -finput-charset=UTF-8 -I`"$work`" -c `"$($f.FullName)`" -o `"$o`"" -NoNewWindow -PassThru; $null=$p.Handle; $jobs+=$p
}
$jobs | ForEach-Object { $_.WaitForExit(); if($_.ExitCode){throw 'Compiling failed'} }
if(-not (Test-Path "$work\icon.res.o")){ & windres.exe -I "$work\assets" -i "$work\assets\Cove.rc" -o "$work\icon.res.o" }
$libs='-ld3d11 -ld3dcompiler -lmfplat -lmfreadwrite -lmfuuid -lmf -lruntimeobject -lshcore -lwindowscodecs -ld2d1 -ldwrite -ldwmapi -lwinhttp -lole32 -loleaut32 -luuid -lshlwapi -lgdi32 -lshell32 -luser32 -lbthprops -liphlpapi -lwtsapi32 -lrasapi32 -lsetupapi -lpsapi' -split ' '
& $gcc -static -s -municode -mwindows -o "$work\film.exe" (Get-ChildItem "$work\*.o" | Where-Object { $_.Name -notin @('film.o','ad.o') -or $_.Name -eq "$name.o" }).FullName $libs; if($LASTEXITCODE){throw 'Linking failed'}
$env:COVE_SHEET=$(if($Sheet){'1'}else{$null}); $env:COVE_STILLS=$Stills; $env:COVE_FROM=$Begin; $env:COVE_TO=$Until; $env:COVE_TALL=$Tall; $env:COVE_UPRIGHT=[int][bool]$Vertical; $env:COVE_EXPOSURES=$Exposures
if(-not $Demo -and -not $Stills -and (-not (Test-Path "$work\score.raw") -or (Get-Item "$here\score.py").LastWriteTime -gt (Get-Item "$work\score.raw").LastWriteTime)){ & python "$here\score.py" "$work\score.raw"; if($LASTEXITCODE){throw 'The score failed'} }
$run=Start-Process "$work\film.exe" '--check' -WorkingDirectory $work -PassThru; $null=$run.Handle; $run.WaitForExit(); $env:COVE_SHEET=$null
Get-Content "$work\film.log"
if(-not $Sheet -and -not $Stills){ Get-ChildItem "$work\cove-*.mp4" | Move-Item -Destination $here -Force }
