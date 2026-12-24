# Runs install.ps1 and uninstall.ps1 on folders made for the test, in place of
# the ones of the user. Part of verify.ps1.
param([Parameter(Mandatory)][string]$Plugin, [Parameter(Mandatory)][string]$Out)
$ErrorActionPreference = 'Stop'
$script:failed = 0
function Confirm-That([string]$what, [bool]$good) {
    if (-not $good) { $script:failed++ }
    Write-Output "$(if ($good) { 'ok    ' } else { 'FAILED' })  $what"
}

if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
$env:USERPROFILE = Join-Path $Out 'user'
$env:APPDATA = Join-Path $Out 'roaming'
$env:LOCALAPPDATA = Join-Path $Out 'local'
$uevr = Join-Path $env:USERPROFILE 'Tools\UEVR-1.05\app'
$installed = Join-Path $env:APPDATA 'UnrealVRMod\CallOfCthulhu'
$saves = Join-Path $env:LOCALAPPDATA 'CallOfCthulhu\Saved\SaveGames'
$source = Join-Path $Out 'profile' # as a later version of the mod may have it
$noGame = 'coc2018vr-no-such-game'
function Write-File([string]$path, [string]$text) {
    New-Item -ItemType Directory -Force -Path (Split-Path $path) | Out-Null
    [IO.File]::WriteAllText($path, $text)
}
function Install-Mod([string]$game = $noGame, [string]$from = $uevr) { & (Join-Path $PSScriptRoot 'install.ps1') -Plugin $Plugin -Source $source -GameProcess $game -Uevr $from | Out-Null }
function Uninstall-Mod([string]$game = $noGame) { & (Join-Path $PSScriptRoot 'uninstall.ps1') -GameProcess $game | Out-Null }
function Read-Live([string]$path) { $full = Join-Path $installed $path; if (Test-Path -LiteralPath $full) { [IO.File]::ReadAllText($full) } }
# Every file and folder, with its contents.
function Get-State([string]$folder) {
    if (-not (Test-Path -LiteralPath $folder)) { return 'nothing' }
    (Get-ChildItem -LiteralPath $folder -Recurse -Force | Sort-Object FullName | ForEach-Object {
        $_.FullName.Substring($folder.Length) + $(if (-not $_.PSIsContainer) { ' ' + (Get-FileHash -LiteralPath $_.FullName).Hash })
    }) -join "`n"
}
function Test-Refusal([scriptblock]$action, [string]$message) { try { & $action; $false } catch { "$_" -match $message } }

foreach ($name in 'UEVRInjector.exe', 'UEVRBackend.dll', 'openxr_loader.dll') { Write-File (Join-Path $uevr $name) $name }
Copy-Item (Join-Path (Split-Path $PSScriptRoot) 'profile') $source -Recurse
Write-File (Join-Path $saves 'SaveSlot_00.sav') 'a save'
$local = Get-State $env:LOCALAPPDATA
$programs = Get-State $env:USERPROFILE

# A player who never opened UEVR.
& (Join-Path $PSScriptRoot 'install.ps1') -Plugin $Plugin -Source $source -GameProcess $noGame | Out-Null # it looks for UEVR by itself
$clean = Get-State $installed
Confirm-That 'the plugin is the one that was built' ((Get-FileHash (Join-Path $installed 'plugins\coc2018vr.dll')).Hash -eq (Get-FileHash $Plugin).Hash)
Confirm-That 'the settings are there' ((Read-Live 'coc2018vr.ini') -eq [IO.File]::ReadAllText((Join-Path $source 'coc2018vr.ini')))
Confirm-That 'the options are there' ((Read-Live 'config.txt') -match '(?m)^VR_SnapTurn=false\r?$')
Uninstall-Mod
Confirm-That 'removing leaves nothing' ((Get-State $env:APPDATA) -notmatch 'CallOfCthulhu')
Install-Mod
Confirm-That 'installing again gives the same' ((Get-State $installed) -eq $clean)
Uninstall-Mod

# A player who has a profile, with another plugin and an older one of ours.
Write-File (Join-Path $installed 'config.txt') "VR_WorldScale=1.300000`nVR_SnapTurn=true`nUI_Size=2.500000`n"
Write-File (Join-Path $installed 'plugins\coc2018vr.dll') 'old plugin'
Write-File (Join-Path $installed 'plugins\other.dll') 'another plugin'
Write-File (Join-Path $installed 'log.txt') 'log'
$before = Get-State $installed
Install-Mod
$first = Get-State $installed
$options = Read-Live 'config.txt'
Confirm-That 'the options of the mod win' ($options -match '(?m)^VR_WorldScale=1\.000000\r?$' -and $options -match '(?m)^VR_SnapTurn=false\r?$' -and $options -notmatch '1\.3|true')
Confirm-That 'the other options stay' ($options -match '(?m)^UI_Size=2\.500000\r?$')
Confirm-That 'the other plugin stays' ((Read-Live 'plugins\other.dll') -eq 'another plugin')
Install-Mod
Confirm-That 'installing over itself changes nothing' ((Get-State $installed) -eq $first)
Uninstall-Mod
Confirm-That 'removing gives back every file' ((Get-State $installed) -eq $before)
Install-Mod
Confirm-That 'installing after removing gives the same' ((Get-State $installed) -eq $first)

# A new version of the mod, after the player changed the settings and UEVR its options.
Write-File (Join-Path $installed 'coc2018vr.ini') 'turn = snap'
Write-File (Join-Path $installed 'config.txt') "VR_WorldScale=0.900000`nUI_Size=3.000000`n"
Write-File (Join-Path $installed 'presets\low.ini') 'of the player'
Write-File (Join-Path $source 'presets\low.ini') 'low quality'
Write-File (Join-Path $source 'extra\only-here.txt') 'extra'
Install-Mod
Confirm-That 'an update keeps the settings of the player' ((Read-Live 'coc2018vr.ini') -eq 'turn = snap')
Confirm-That 'and puts the options of the mod back' ((Read-Live 'config.txt') -match '1\.000000' -and (Read-Live 'config.txt') -match '3\.000000')
Confirm-That 'files that are new in the profile are installed too' ((Read-Live 'presets\low.ini') -eq 'low quality' -and (Read-Live 'extra\only-here.txt') -eq 'extra')
Remove-Item -LiteralPath (Join-Path $source 'presets') -Recurse -Force
Install-Mod
Confirm-That 'a file that the mod no longer has goes back' ((Read-Live 'presets\low.ini') -eq 'of the player')
Uninstall-Mod
Remove-Item -LiteralPath (Join-Path $installed 'presets') -Recurse -Force
Confirm-That 'removing after updates gives back every file' ((Get-State $installed) -eq $before)
Uninstall-Mod
Confirm-That 'removing twice does nothing' ((Get-State $installed) -eq $before)

# Interrupted while copying: the next one still knows what was the player's.
Install-Mod
$record = Join-Path $installed 'coc2018vr-backup\installed.json'
$state = Get-Content -LiteralPath $record -Raw | ConvertFrom-Json
foreach ($file in $state.files) { $file.hash = $null }
Write-File $record (ConvertTo-Json $state -Depth 4)
Write-File (Join-Path $installed 'coc2018vr.ini') 'half'
Install-Mod
Confirm-That 'an interrupted install can be repeated' ((Read-Live 'coc2018vr.ini') -eq [IO.File]::ReadAllText((Join-Path $source 'coc2018vr.ini')))
Uninstall-Mod
Confirm-That 'and removed' ((Get-State $installed) -eq $before)

# Refusals, that change nothing.
$running = (Get-Process -Id $PID).ProcessName
Confirm-That 'refuses with the game open' (Test-Refusal { Install-Mod $running } 'The game is open')
Confirm-That 'refuses without UEVR' (Test-Refusal { Install-Mod $noGame $Out } 'UEVRInjector.exe is not in')
New-Item -ItemType Directory (Join-Path $env:LOCALAPPDATA 'CallOfCthulhu\coc2018vr-backup') | Out-Null
Confirm-That 'refuses during a test of the mod' (Test-Refusal { Install-Mod } 'A test of the mod is running')
Remove-Item (Join-Path $env:LOCALAPPDATA 'CallOfCthulhu\coc2018vr-backup')
Confirm-That 'and changed nothing' ((Get-State $installed) -eq $before)
Install-Mod
$now = Get-State $installed
Confirm-That 'refuses to remove with the game open' (Test-Refusal { Uninstall-Mod $running } 'The game is open')
Confirm-That 'and removed nothing' ((Get-State $installed) -eq $now)
Uninstall-Mod

Confirm-That 'the saves were not touched' ((Get-State $env:LOCALAPPDATA) -eq $local)
Confirm-That 'nor the folder of UEVR' ((Get-State $env:USERPROFILE) -eq $programs)
if ($script:failed) { throw "$($script:failed) checks failed." }
Write-Output 'test-install: OK'
