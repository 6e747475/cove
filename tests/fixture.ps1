# Run in Windows PowerShell 5.1. This session advertises metadata only. No audio is created.
$ErrorActionPreference='Stop'
$null=[Windows.Media.Playback.MediaPlayer,Windows.Media.Playback,ContentType=WindowsRuntime]
$null=[Windows.Media.MediaPlaybackType,Windows.Media,ContentType=WindowsRuntime]
$null=[Windows.Media.MediaPlaybackStatus,Windows.Media,ContentType=WindowsRuntime]
$null=[Windows.Media.SystemMediaTransportControlsTimelineProperties,Windows.Media,ContentType=WindowsRuntime]
$null=[Windows.Storage.StorageFile,Windows.Storage,ContentType=WindowsRuntime]
$null=[Windows.Storage.Streams.RandomAccessStreamReference,Windows.Storage.Streams,ContentType=WindowsRuntime]
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$player = New-Object Windows.Media.Playback.MediaPlayer
try {
  $player.CommandManager.IsEnabled=$false
  $c=$player.SystemMediaTransportControls
  $c.IsEnabled=$true
  $c.IsPlayEnabled=$true
  $c.IsPauseEnabled=$true
  $c.IsPreviousEnabled=$true
  $c.IsNextEnabled=$true
  $u=$c.DisplayUpdater
  $u.Type=[Windows.Media.MediaPlaybackType]::Music
  $u.MusicProperties.Title='Cove SMTC fixture'
  $u.MusicProperties.Artist='Cove self-test'
  $u.MusicProperties.AlbumTitle='Silent test'
  $artwork=Join-Path (Resolve-Path "$PSScriptRoot\..\build") 'compact.png'
  if(Test-Path $artwork){
    $await=[System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {$_.Name -eq 'AsTask' -and $_.IsGenericMethodDefinition -and $_.GetGenericArguments().Count -eq 1 -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'} | Select-Object -First 1
    $op=[Windows.Storage.StorageFile]::GetFileFromPathAsync($artwork)
    $task=$await.MakeGenericMethod([Windows.Storage.StorageFile]).Invoke($null,@($op))
    $file=$task.GetAwaiter().GetResult()
    $u.Thumbnail=[Windows.Storage.Streams.RandomAccessStreamReference]::CreateFromFile($file)
  }
  $u.Update()
  $t=New-Object Windows.Media.SystemMediaTransportControlsTimelineProperties
  $t.StartTime=[TimeSpan]::Zero
  $t.MinSeekTime=[TimeSpan]::Zero
  $t.EndTime=[TimeSpan]::FromSeconds(210)
  $t.MaxSeekTime=$t.EndTime
  $t.Position=[TimeSpan]::FromSeconds(84)
  $c.UpdateTimelineProperties($t)
  $c.PlaybackStatus=[Windows.Media.MediaPlaybackStatus]::Playing
  Start-Sleep -Milliseconds 900
  & "$PSScriptRoot\..\build\media-probe.exe" fixture
  if ($LASTEXITCODE -ne 0){throw 'SMTC test failed'}
} finally {
  if ($c) { $c.IsEnabled=$false }
  $player.Dispose()
}
