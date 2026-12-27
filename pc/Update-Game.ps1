<#
Fetches the newest version of the game from GitHub over this one. Run it by double-clicking Update-Game.bat, which then builds and
opens the game. What Unreal has built and what you have saved stay as they are.
#>
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # the bar would make the download many times slower
$Source = 'https://github.com/nikkochapman-oss/kombat-war/archive/refs/heads/frontline-3d.zip'
$Game = Split-Path $PSScriptRoot
$Work = Join-Path $env:TEMP 'kombat-war-update'

function Copy-Folder($From, $To, $How) {
    robocopy $From $To $How /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "Copying to $To failed. Is Unreal still open? Close it and try again." }
}

if (Get-Process UnrealEditor -ErrorAction SilentlyContinue) { throw 'Unreal is still open. Close it and try again.' }
if (Test-Path $Work) { Remove-Item $Work -Recurse -Force }
New-Item $Work -ItemType Directory | Out-Null

Write-Host 'Fetching the newest version' -ForegroundColor Green
$zip = Join-Path $Work 'new.zip'
Invoke-WebRequest $Source -OutFile $zip -UseBasicParsing
Expand-Archive $zip $Work
$new = (Get-ChildItem $Work -Directory).FullName

Copy-Folder $new $Game '/E'
# Source files that no longer exist have to go, or Unreal would go on compiling them.
Copy-Folder (Join-Path $new 'pc\KombatWar\Source') (Join-Path $Game 'pc\KombatWar\Source') '/MIR'
Remove-Item $Work -Recurse -Force
Write-Host 'This is the newest version now.' -ForegroundColor Green
exit 0
