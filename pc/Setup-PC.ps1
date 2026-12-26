<#
Installs what the PC version of Kombat-War needs, on Windows 10 or 11. Run it by double-clicking Setup-PC.bat.
Anything that is already there is left alone. Unreal Engine itself comes from the Epic Games Launcher; the last lines say how.
#>
$ErrorActionPreference = 'Stop'
$NeededGB = 250   # the engine, Visual Studio, the project and room for Unreal's caches

# Visual Studio 2022 and not 2026: Unreal 5.9 was built with it, and it refuses the compiler that the newest 2026 brings.
$Compiler = @(
    'Microsoft.VisualStudio.Workload.NativeDesktop', 'Microsoft.VisualStudio.Workload.NativeGame', 'Microsoft.VisualStudio.Workload.ManagedDesktop',
    'Microsoft.VisualStudio.Component.VC.14.44.17.14.x86.x64', 'Microsoft.VisualStudio.Component.VC.14.44.17.14.ATL', 'Microsoft.VisualStudio.Component.Windows11SDK.26100',
    'Microsoft.Net.Component.4.8.TargetingPack', 'Component.Unreal.Ide', 'Component.Unreal.Debugger'
)

function Show-Computer {
    $memory = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB)
    $cards = (Get-CimInstance Win32_VideoController).Name -join ', '
    $free = [math]::Round((Get-PSDrive ($PSScriptRoot.Substring(0, 1))).Free / 1GB)
    Write-Host "This PC: $memory GB memory, $cards, $free GB free on this drive"
    if ($memory -lt 30) { Write-Warning 'Unreal is comfortable with 32 GB of memory. With less, close other programs while it runs.' }
    if ($free -lt $NeededGB) { Write-Warning "About $NeededGB GB of free space is recommended." }
}

function Install-Program($Id, $Name, $Override) {
    winget list --id $Id --exact --accept-source-agreements | Out-Null
    if ($LASTEXITCODE -eq 0) { Write-Host "Already here: $Name"; return }
    Write-Host "Installing: $Name"
    $more = if ($Override) { @('--override', $Override) } else { @() }
    winget install --id $Id --exact --accept-package-agreements --accept-source-agreements @more
    if ($LASTEXITCODE -ne 0) { throw "$Name could not be installed (winget says $LASTEXITCODE)" }
}

Show-Computer
Install-Program 'Git.Git' 'Git'
Install-Program 'EpicGames.EpicGamesLauncher' 'Epic Games Launcher'
Install-Program 'Microsoft.VisualStudio.2022.Community' 'Visual Studio 2022 Community, about 15 GB' `
    ('--passive --wait ' + (($Compiler | ForEach-Object { "--add $_" }) -join ' '))

Write-Host ''
Write-Host 'Now Unreal Engine:' -ForegroundColor Green
Write-Host '  1. Open the Epic Games Launcher and sign in.'
Write-Host '  2. Unreal Engine > Library > the + beside "Engine Versions" > choose 5.9 > Install.'
Write-Host '  3. When it has finished, double-click Build-Game.bat in this folder.'
