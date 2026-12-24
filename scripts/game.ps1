# Runs a script of the simulated headset in the real game, with UEVR and the
# plugin, on a hidden desktop and without sound. See docs/testes-no-jogo.md.
param(
    [Parameter(Mandatory, ParameterSetName = 'Run')][string]$Script,
    # Undoes what a test that did not end left behind, and nothing else.
    [Parameter(Mandatory, ParameterSetName = 'Restore')][switch]$Restore,
    [string]$Game = 'C:\GOG Games\Call of Cthulhu\Cya\Binaries\Win64\CallOfCthulhu.exe',
    [string]$Uevr = (Join-Path $env:USERPROFILE 'Tools\UEVR-1.05\app'),
    [string]$Out,
    # Seconds between the window of the game and UEVR.
    [Parameter(ParameterSetName = 'Run')][int]$Settle = 15,
    # The script leaves the game by the menu. Seconds it may take to close.
    [Parameter(ParameterSetName = 'Run')][int]$Quit,
    # To find out where a defect comes from. Without UEVR there is no headset,
    # and the script goes to the menus through the keyboard.
    [Parameter(ParameterSetName = 'Run')][ValidateSet('plugin', 'uevr')][string]$Without,
    # Folder with the saves to use instead of the player's, like the "saves" of
    # an earlier test.
    [Parameter(ParameterSetName = 'Run')][string]$Saves,
    # Settings of the mod to use instead of the ones in the folder "profile".
    [Parameter(ParameterSetName = 'Run')][string]$Config,
    # Options of UEVR to use instead of the ones in the folder "profile".
    [Parameter(ParameterSetName = 'Run')][string]$UevrOptions,
    # What to list of the classes and objects of the game, in explore.txt. See
    # docs/mapa-do-jogo.md.
    [Parameter(ParameterSetName = 'Run')][string]$Explore
)
$ErrorActionPreference = 'Stop'
# UEVR takes some 20 seconds to start, in which the game reaches the title.
if ($Without -eq 'uevr' -and -not $PSBoundParameters.ContainsKey('Settle')) { $Settle = 40 }
$root = Split-Path $PSScriptRoot
$build = Join-Path $root 'build'
$task = 'coc2018vr-game'

# The runner starts in another folder. A "\" at the end would escape the quote
# that closes the argument.
function Resolve-FullPath([string]$path) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($path).TrimEnd('\') }

function Get-SystemRuntime {
    foreach ($key in 'HKLM:\SOFTWARE\Khronos\OpenXR\1', 'HKCU:\SOFTWARE\Khronos\OpenXR\1') {
        (Get-ItemProperty $key -ErrorAction SilentlyContinue).ActiveRuntime
    }
}

# Registering the task again would take it from the test that is using it.
if ((Get-ScheduledTask $task -ErrorAction SilentlyContinue).State -eq 'Running') { throw 'Another test is running.' }

$Game = Resolve-FullPath $Game
$Uevr = Resolve-FullPath $Uevr
$name = 'restore'
if (-not $Restore) {
    $Script = Resolve-FullPath $Script
    foreach ($path in $Script, $Game, $Uevr) { if (-not (Test-Path -LiteralPath $path)) { throw "Not found: $path" } }
    $name = [IO.Path]::GetFileNameWithoutExtension($Script)
}
# So that no test runs with an old plugin.
& (Join-Path $PSScriptRoot 'build.ps1') | Out-Null

if (-not $Out) { $Out = Join-Path $root "out\game\$(Get-Date -Format 'yyyyMMdd-HHmmss')-$name" }
$Out = Resolve-FullPath $Out
$log = Join-Path $Out 'runner.log'
if (Test-Path -LiteralPath $log) { throw "$Out already has the result of a test." }

$local = Join-Path $env:LOCALAPPDATA 'CallOfCthulhu'
$options = [ordered]@{
    game = $Game; uevr = $Uevr; plugin = Join-Path $build 'coc2018vr.dll'; headset = Join-Path $build 'coc2018vr_headset.json'
    script = $Script; out = $Out; settle = $Settle
    saved = Join-Path $local 'Saved'; backup = Join-Path $local 'coc2018vr-backup'
    profile = Join-Path $env:APPDATA 'UnrealVRMod\CallOfCthulhu'
}
if ($Restore) { $options.restore = 1 }
else {
    if (-not $Config) { $Config = Join-Path $root 'profile\coc2018vr.ini' }
    if (-not $UevrOptions) { $UevrOptions = Join-Path $root 'profile\config.txt' }
    $options.config = Resolve-FullPath $Config
    $options.'uevr-options' = Resolve-FullPath $UevrOptions
    foreach ($path in $options.config, $options.'uevr-options') { if (-not (Test-Path -LiteralPath $path)) { throw "Not found: $path" } }
}
if ($Quit) { $options.quit = $Quit }
if ($Without) { $options.without = $Without }
if ($Saves) {
    $options.saves = Resolve-FullPath $Saves
    if (-not (Test-Path -LiteralPath $options.saves)) { throw "Not found: $($options.saves)" }
}
if ($Explore) {
    if ($Without) { throw '-Explore needs UEVR and the plugin.' }
    $options.explore = Resolve-FullPath $Explore
    if (-not (Test-Path -LiteralPath $options.explore)) { throw "Not found: $($options.explore)" }
}
$arguments = ($options.GetEnumerator() | ForEach-Object { "--$($_.Key) `"$($_.Value)`"" }) -join ' '

# The game needs the session of the user, which an agent may not be in, and a
# process that is not elevated, or OpenXR would start the runtime of the system.
# The runner does the whole test by itself: if this script is interrupted, the
# game still closes and the files are still put back.
$user = [Security.Principal.WindowsIdentity]::GetCurrent().Name
$settings = New-ScheduledTaskSettingsSet -Priority 6 -ExecutionTimeLimit (New-TimeSpan -Hours 3) `
    -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
$runtime = Get-SystemRuntime
Register-ScheduledTask $task -Force -Settings $settings `
    -Action (New-ScheduledTaskAction -Execute (Join-Path $build 'coc2018vr_runner.exe') -Argument $arguments) `
    -Principal (New-ScheduledTaskPrincipal -UserId $user -LogonType Interactive -RunLevel Limited) | Out-Null
try {
    Start-ScheduledTask $task
    $shown = 0
    $result = $null
    $silent = Get-Date
    while (-not $result) {
        Start-Sleep -Milliseconds 500
        $lines = @(if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Encoding UTF8 })
        for (; $shown -lt $lines.Count; $shown++) { Write-Output $lines[$shown] }
        $result = $lines | Where-Object { $_ -match '^\S+ result: ' }
        if ((Get-ScheduledTask $task).State -eq 'Running') { $silent = Get-Date }
        elseif (-not $result -and ((Get-Date) - $silent).TotalSeconds -gt 15) {
            throw "The runner stopped without a result, code $((Get-ScheduledTaskInfo $task).LastTaskResult). Is $user logged on?"
        }
    }
} finally {
    Unregister-ScheduledTask $task -Confirm:$false
}

Write-Output "Output: $Out"
if ("$(Get-SystemRuntime)" -ne "$runtime") { throw 'The OpenXR runtime of the system changed during the test.' }
if ($result -notmatch 'result: ok$') { throw "The test failed: $result" }
