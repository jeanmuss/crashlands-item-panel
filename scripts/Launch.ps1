$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$runtime=Join-Path $root 'work/runtime'
$exe=Join-Path $runtime 'Crashlands.exe'
if(!(Test-Path -LiteralPath $exe)){throw 'Run scripts/Prepare.ps1 first.'}
if(Get-Process Crashlands -ErrorAction SilentlyContinue){throw 'Close Crashlands first.'}
$sourceData=Join-Path $env:LOCALAPPDATA 'Crashlands'
$backup=Join-Path $root ('backups/'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
if(Test-Path -LiteralPath $sourceData){
 foreach($file in Get-ChildItem -LiteralPath $sourceData -File -Recurse -Force){
  $destination=Join-Path $backup $file.FullName.Substring($sourceData.Length+1)
  New-Item -ItemType Directory -Force (Split-Path $destination) | Out-Null
  Copy-Item -LiteralPath $file.FullName -Destination $destination
  if((Get-FileHash $file.FullName).Hash -ne (Get-FileHash $destination).Hash){throw 'Save backup mismatch'}
 }
}
$process=Start-Process -FilePath $exe -WorkingDirectory $runtime -PassThru
$panelScript=Join-Path $root 'src/panel-preview.ps1'
$panelArgs=@('-NoProfile','-STA','-ExecutionPolicy','Bypass','-File',('"{0}"' -f $panelScript),'-GameProcessId',$process.Id)
$profiles=@(Get-ChildItem -LiteralPath (Join-Path $backup 'Game') -Filter 'user-*.json' -ErrorAction SilentlyContinue)
$free=$profiles.Count -gt 0
foreach($profile in $profiles){
 try{
  $keys=(Get-Content -LiteralPath $profile.FullName -Encoding UTF8 -TotalCount 1 | ConvertFrom-Json).keyboard_hotkeys
  if(!$keys -or @($keys.PSObject.Properties).Count -eq 0 -or $keys.PSObject.Properties.Value -contains 119){$free=$false}
 }catch{$free=$false}
}
if($free){$panelArgs+='-EnableToggle'}
$panel=Start-Process powershell.exe -WindowStyle Hidden -ArgumentList $panelArgs -RedirectStandardError (Join-Path $runtime 'panel-error.log') -PassThru
$process.WaitForExit()
exit $process.ExitCode
