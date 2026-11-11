param([Parameter(Mandatory=$true)][string]$GameDirectory)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$game=(Resolve-Path -LiteralPath $GameDirectory).Path
$runtime=Join-Path $root 'work/runtime'
if(Test-Path $runtime){throw 'Move the existing work/runtime aside first.'}
if($game.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Select the original Steam installation outside this repository.'}
$deps=Join-Path $root 'dependencies'
function Check-File($path,$hash){
 if((Get-FileHash -LiteralPath $path).Hash -ne $hash){throw "Unexpected SHA256: $path"}
}
Check-File (Join-Path $game 'Crashlands.exe') 'A0FA1008F3F9903701765DC168C25C68BBA95BDA248899D60E325C6A1C9A4B4D'
Check-File (Join-Path $deps 'AuriePatcher.exe') '4D3AEC439DBBA5209AD48FB0A40D6324406247FE678541DF9031F5B89363D536'
Check-File (Join-Path $deps 'AurieCore.dll') '18E3A1DE980F487A6B3858B673D2030E96984DD96DE3A047B43A263A5BA829AE'
Check-File (Join-Path $deps 'YYToolkit.dll') 'AE7809F136F9222E5F49393D7CE7C3AD4C375C171308E2414660946D4BA0378A'
Check-File (Join-Path $root 'dist/ZZCrashlandsProbe.dll') '5B19186C4C164C070AC4E8F4FB9F5E3F15A013E91DDEB5F8E0AD456397958B24'
foreach($name in 'data.win','ui_text_en.json','ui_text_zh-cn.json'){
 if(!(Test-Path -LiteralPath (Join-Path $game $name) -PathType Leaf)){throw "Missing game file: $name"}
}
$stage=Join-Path $root ('work/setup-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $stage | Out-Null
Get-ChildItem -LiteralPath $game -File | Where-Object {$_.Extension -ne '.log'} | Copy-Item -Destination $stage
if(Test-Path (Join-Path $game 'Rumpus')){Copy-Item (Join-Path $game 'Rumpus') $stage -Recurse}
Check-File (Join-Path $stage 'Crashlands.exe') 'A0FA1008F3F9903701765DC168C25C68BBA95BDA248899D60E325C6A1C9A4B4D'
$native=Join-Path $stage 'mods/Native'
$aurie=Join-Path $stage 'mods/aurie'
New-Item -ItemType Directory -Force $native,$aurie | Out-Null
Copy-Item (Join-Path $deps 'AurieCore.dll') $native
Copy-Item (Join-Path $deps 'YYToolkit.dll') $aurie
Copy-Item (Join-Path $root 'dist/ZZCrashlandsProbe.dll') $aurie
Set-Content -LiteralPath (Join-Path $stage 'steam_appid.txt') -Value '391730' -Encoding ASCII
Push-Location $stage
try {
 & (Join-Path $deps 'AuriePatcher.exe') 'Crashlands.exe' 'mods/Native/AurieCore.dll' install
 if($LASTEXITCODE -ne 0){throw "AuriePatcher failed: $LASTEXITCODE"}
} finally {Pop-Location}
Move-Item -LiteralPath $stage -Destination $runtime
Write-Host 'Runtime prepared. Start with Launch.cmd.'
