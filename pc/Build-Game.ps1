<#
Compiles Kombat-War, builds the village if it is not there yet, and opens it in Unreal. Run it by double-clicking Build-Game.bat.
    Build-Game.bat           compile and open
    Build-Game.bat -Rebuild  also build the village again, after its files in pc/art have changed
#>
param([switch] $Rebuild, [string] $Map = 'village')
$ErrorActionPreference = 'Stop'
$Version = '5.9'
$Project = Join-Path $PSScriptRoot 'KombatWar\KombatWar.uproject'

function Find-Unreal {
    $entry = Get-ItemProperty "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$Version" -ErrorAction SilentlyContinue
    if (-not $entry) { throw "Unreal Engine $Version is not installed. Run Setup-PC.bat first and follow its last lines." }
    Join-Path $entry.InstalledDirectory 'Engine'
}

function Invoke-Step($Title, $Program, $Arguments) {
    Write-Host "`n$Title" -ForegroundColor Green
    $process = Start-Process $Program -ArgumentList $Arguments -Wait -PassThru -NoNewWindow
    if ($process.ExitCode -ne 0) { throw "$Title failed. Send Claude the last lines above, or the newest file in pc\KombatWar\Saved\Logs." }
}

$Engine = Find-Unreal
$Editor = Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
Invoke-Step 'Compiling' (Join-Path $Engine 'Build\BatchFiles\Build.bat') "KombatWarEditor Win64 Development -Project=`"$Project`" -WaitMutex"

$Level = Join-Path $PSScriptRoot "KombatWar\Content\Maps\$Map.umap"
if ($Rebuild -or -not (Test-Path $Level)) {
    $script = (Join-Path $PSScriptRoot 'KombatWar\Content\Python\build_map.py') -replace '\\', '/'
    Invoke-Step "Building the $Map (the first time takes a while: Unreal prepares every picture and material)" $Editor `
        "`"$Project`" -ExecutePythonScript=`"$script $Map`""
}
Write-Host "`nOpening Unreal. Press Play (Alt+P) to walk around: WASD moves, Q and E turn, the mouse wheel zooms." -ForegroundColor Green
Start-Process $Editor "`"$Project`""
