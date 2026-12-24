# Builds the mod and installs it in the profile that UEVR keeps for the game,
# with a backup of what was there. Undo it with uninstall.ps1. Running it again
# updates the mod. See docs/como-jogar.md.
param(
    [string]$Uevr = (Join-Path $env:USERPROFILE 'Tools\UEVR-1.05\app'),
    # A plugin that is already built, instead of building it now.
    [string]$Plugin,
    # The profile of the mod. Every file in it is installed, whatever it is.
    [string]$Source = (Join-Path (Split-Path $PSScriptRoot) 'profile'),
    [string]$GameProcess = 'CallOfCthulhu'
)
. (Join-Path $PSScriptRoot 'installation.ps1')

# The options of UEVR that the mod does not set stay as the player left them.
function Merge-Options([string]$from, [string]$into) {
    $wanted = [ordered]@{}
    foreach ($line in [IO.File]::ReadAllLines($from)) { if ($line -match '^([^=]+)=') { $wanted[$Matches[1]] = $line } }
    $lines = @(if (Test-Path -LiteralPath $into) { [IO.File]::ReadAllLines($into) })
    $merged = @(foreach ($line in $lines) {
        $name = $line.Split('=')[0]
        if ($wanted.Contains($name)) { $wanted[$name]; $wanted.Remove($name) } else { $line }
    }) + @($wanted.Values)
    [IO.File]::WriteAllLines($into, [string[]]$merged)
}

foreach ($name in 'UEVRInjector.exe', 'UEVRBackend.dll', 'openxr_loader.dll') {
    if (-not (Test-Path -LiteralPath (Join-Path $Uevr $name))) { throw "$name is not in $Uevr. Extract UEVR 1.05 there, or say where it is with -Uevr <folder>." }
}
Assert-GameClosed $GameProcess
if (-not $Plugin) {
    & (Join-Path $PSScriptRoot 'build.ps1') | Out-Null
    $Plugin = Join-Path (Split-Path $PSScriptRoot) 'build\coc2018vr.dll'
}

$sources = [ordered]@{ 'plugins\coc2018vr.dll' = (Resolve-Path -LiteralPath $Plugin).ProviderPath }
$root = (Resolve-Path -LiteralPath $Source).ProviderPath.TrimEnd('\')
foreach ($file in Get-ChildItem -LiteralPath $root -Recurse -File | Sort-Object FullName) { $sources[$file.FullName.Substring($root.Length + 1)] = $file.FullName }

$state = Read-Record
$fresh = -not $state
$unfinished = "$backup.new" # nothing was installed yet if it is there
if ($fresh) {
    if (Test-Path -LiteralPath $unfinished) { Remove-Item -LiteralPath $unfinished -Recurse -Force }
    $state = [pscustomobject]@{ files = @(); folders = @() }
}

# What an earlier version of the mod had and this one does not.
foreach ($file in @($state.files | Where-Object { -not $sources.Contains($_.path) })) {
    Undo-File $file
    $state.files = @($state.files | Where-Object { $_.path -ne $file.path })
}

$kept = @()
$copies = Join-Path $(if ($fresh) { $unfinished } else { $backup }) 'files'
foreach ($path in $sources.Keys) {
    $live = Join-Path $installed $path
    $file = $state.files | Where-Object { $_.path -eq $path }
    if (-not $file) {
        $file = [pscustomobject]@{ path = $path; hash = $null; original = (Test-Path -LiteralPath $live -PathType Leaf) }
        if ($file.original) { Copy-Checked $live (Join-Path $copies $path) }
        $state.files += $file
        for ($folder = Split-Path $path; ; $folder = Split-Path $folder) {
            if (-not (Test-Path -LiteralPath (Join-Path $installed $folder)) -and $state.folders -notcontains $folder) { $state.folders += $folder }
            if (-not $folder) { break }
        }
    }
    # The settings of the player survive an update of the mod.
    $now = Get-Hash $live
    if ($path -notin 'plugins\coc2018vr.dll', 'config.txt' -and $file.hash -and $now -and $now -ne $file.hash) { $kept += $path }
    else { $file.hash = $null }
}
if ($fresh) {
    New-Folder $unfinished
    Save-Record $state (Join-Path $unfinished 'installed.json')
    Move-Item -LiteralPath $unfinished -Destination $backup
} else { Save-Record $state }

foreach ($file in $state.files) {
    if ($kept -contains $file.path) { continue }
    $live = Join-Path $installed $file.path
    if ($file.path -eq 'config.txt') { Merge-Options $sources[$file.path] $live }
    else { Copy-Checked $sources[$file.path] $live }
    $file.hash = Get-Hash $live
}
Save-Record $state

Write-Output "Installed in $installed"
foreach ($file in $state.files) {
    Write-Output "  $($file.path)$(if ($kept -contains $file.path) { ', kept with your changes. What is new in it uses the defaults' })"
}
Write-Output "Backup of what was there: $backup"
Write-Output "Next: open the game, and then $(Join-Path $Uevr 'UEVRInjector.exe'). See docs\como-jogar.md."
