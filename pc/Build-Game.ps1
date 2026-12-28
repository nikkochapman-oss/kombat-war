<#
Compiles Kombat-War, builds the village if it is not there yet, and opens it in Unreal. Run it by double-clicking Build-Game.bat.
    Build-Game.bat           compile and open
    Build-Game.bat -Rebuild  also build the village again, after its files in pc/art have changed
    Build-Game.bat -Unreal "D:\Epic Games\UE_5.9"  if it does not find Unreal by itself
#>
param([switch] $Rebuild, [string] $Map = 'village', [string] $Unreal)
$ErrorActionPreference = 'Stop'
$Version = '5.9'
$Project = Join-Path $PSScriptRoot 'KombatWar\KombatWar.uproject'

# Every folder in which Unreal may lie. Newer launchers no longer write the registry key that older ones did, so ask everywhere.
function Get-UnrealFolders {
    if ($Unreal) { $Unreal }
    Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\*' -ErrorAction SilentlyContinue | ForEach-Object { $_.InstalledDirectory }
    $list = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $list) { (Get-Content $list -Raw | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -like 'UE_*' } | ForEach-Object { $_.InstallLocation } }
    $builds = Get-Item 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    if ($builds) { $builds.Property | ForEach-Object { $builds.GetValue($_) } }
    foreach ($drive in Get-PSDrive -PSProvider FileSystem) {
        foreach ($parent in 'Program Files\Epic Games', 'Epic Games', 'Games', 'Unreal', '') {
            Get-ChildItem (Join-Path $drive.Root $parent) -Directory -Filter 'UE_*' -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName }
        }
    }
}

function Find-Unreal {
    $others = @()
    foreach ($folder in Get-UnrealFolders | Where-Object { $_ } | Select-Object -Unique) {
        $about = Join-Path $folder 'Engine\Build\Build.version'
        if (-not (Test-Path $about)) { continue }
        $number = Get-Content $about -Raw | ConvertFrom-Json
        $found = "$($number.MajorVersion).$($number.MinorVersion)"
        if ($found -eq $Version) { Write-Host "Unreal Engine $Version is in $folder"; return Join-Path $folder 'Engine' }
        $others += "$found in $folder"
    }
    if ($others) { throw "This game needs Unreal Engine $Version, and here is only: $($others -join ', '). Install $Version in the Epic Games Launcher: Unreal Engine > Library > +." }
    throw "Unreal Engine $Version was not found. In the Epic Games Launcher, look under Unreal Engine > Library whether $Version is there and finished. If it is, tell this script where: Build-Game.bat -Unreal `"D:\some folder\UE_$Version`""
}

# Puts what Claude needs to know about a failure into one file and on the clipboard.
function Save-Report($Title) {
    $logs = @(
        (Join-Path $env:LOCALAPPDATA 'UnrealBuildTool\Log.txt')
        (Join-Path $Engine 'Programs\UnrealBuildTool\Log.txt')
        (Join-Path $PSScriptRoot 'KombatWar\Saved\Logs\KombatWar.log')
    ) | Where-Object { (Test-Path $_) -and (Get-Item $_).LastWriteTime -gt $Started }
    $report = @("$Title failed, $(Get-Date)", "Unreal: $Engine")
    foreach ($log in $logs) {
        $lines = Get-Content $log
        $report += '', "== $log, first errors"
        $report += $lines | Where-Object { $_ -match '\berror\b|Traceback|fatal|exception|Assertion' } | Select-Object -First 60
        $report += '', "== $log, last lines"
        $report += $lines | Select-Object -Last 60
    }
    $report | Set-Content $ReportFile -Encoding UTF8
    $report -join "`r`n" | Set-Clipboard
    Write-Host "`nIt is all on the clipboard: press Ctrl+V in the chat with Claude. It is also in $ReportFile" -ForegroundColor Yellow
}

function Invoke-Step($Title, $Program, $Arguments) {
    Write-Host "`n$Title" -ForegroundColor Green
    $process = Start-Process $Program -ArgumentList $Arguments -Wait -PassThru -NoNewWindow
    if ($process.ExitCode -ne 0) { Save-Report $Title; throw "$Title failed." }
}

$Started = Get-Date
$ReportFile = Join-Path $PSScriptRoot 'What-went-wrong.txt'
if (Test-Path $ReportFile) { $Rebuild = $true; Remove-Item $ReportFile }   # the last run failed, so do all of it again
$Engine = Find-Unreal
$Editor = Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
Invoke-Step 'Compiling' (Join-Path $Engine 'Build\BatchFiles\Build.bat') "KombatWarEditor Win64 Development -Project=`"$Project`" -WaitMutex"

$Level = Join-Path $PSScriptRoot "KombatWar\Content\Maps\$Map.umap"
if ($Rebuild -or -not (Test-Path $Level)) {
    $script = (Join-Path $PSScriptRoot 'KombatWar\Content\Python\build_map.py') -replace '\\', '/'
    try {
        Invoke-Step "Building the $Map (the first time takes a while: Unreal prepares every picture and material)" $Editor `
            "`"$Project`" -ExecutePythonScript=`"$script $Map`""
        # Unreal ends without a complaint even when the script has failed, so ask its log.
        $log = Join-Path $PSScriptRoot 'KombatWar\Saved\Logs\KombatWar.log'
        if (-not (Select-String 'Kombat-War: .* is ready' $log -Quiet)) { Save-Report "Building the $Map"; throw "Building the $Map failed." }
    } catch {
        if (-not (Test-Path $Level)) { throw }
        Write-Warning "The $Map is not complete, but there is something to look at. Please send Claude what is on the clipboard."
        Read-Host 'Press Enter to open it'
    }
}
Write-Host "`nOpening Unreal. Press Play (Alt+P) for the test battle: click one of your people, then where he should go or whom he should fire at. Enter ends the turn." -ForegroundColor Green
Start-Process $Editor "`"$Project`""
