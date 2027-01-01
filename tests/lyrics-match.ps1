$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot\.."
try {
  New-Item -ItemType Directory -Path build -Force | Out-Null
  & g++.exe -std=c++20 -Os -finput-charset=UTF-8 -static tests/lyrics-match.cpp -o build/lyrics-match.exe -lruntimeobject -lwinhttp -lole32 -loleaut32 -luuid -luser32
  if($LASTEXITCODE){throw 'Lyrics test compilation failed'}
  & .\build\lyrics-match.exe
  if($LASTEXITCODE){throw 'Offline lyrics tests failed'}
} finally {
  Pop-Location
}
