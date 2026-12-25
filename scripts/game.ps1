# Runs a script of the simulated headset in the real game, with UEVR and the
# plugin, on a hidden desktop unless -Visible, and without sound. See docs/testes-no-jogo.md.
param(
    [Parameter(Mandatory, ParameterSetName = 'Run')][Parameter(Mandatory, ParameterSetName = 'Next')][string]$Script,
    # Leaves the game open at the end, for other scripts with -Next.
    [Parameter(ParameterSetName = 'Run')][switch]$Keep,
    # Minutes without a script after which the game that was kept closes.
    [Parameter(ParameterSetName = 'Run')][ValidateRange(1, 150)][int]$Idle = 15,
    # Runs the script in the game that -Keep left open, from the scene it is in.
    [Parameter(Mandatory, ParameterSetName = 'Next')][switch]$Next,
    # Closes the game that -Keep left open and puts the files of the player back.
    [Parameter(Mandatory, ParameterSetName = 'Close')][switch]$Close,
    # Undoes what a test that did not end left behind, and nothing else.
    [Parameter(Mandatory, ParameterSetName = 'Restore')][switch]$Restore,
    [string]$Game = 'C:\GOG Games\Call of Cthulhu\Cya\Binaries\Win64\CallOfCthulhu.exe',
    [string]$Uevr = (Join-Path $env:USERPROFILE 'Tools\UEVR-1.05\app'),
    [string]$Out,
    # Seconds between the window of the game and UEVR.
    [Parameter(ParameterSetName = 'Run')][int]$Settle = 15,
    # On the desktop of the user, and not on a hidden one. Only if they ask for it.
    [Parameter(ParameterSetName = 'Run')][switch]$Visible,
    # The script leaves the game by the menu. Seconds it may take to close.
    [Parameter(ParameterSetName = 'Run')][int]$Quit,
    # To find out where a defect comes from. Without UEVR there is no headset,
    # and the script goes to the menus through the keyboard.
    [Parameter(ParameterSetName = 'Run')][ValidateSet('plugin', 'uevr')][string]$Without,
    # Folder with the saves to use instead of the player's, like the "saves" of
    # an earlier test.
    [Parameter(ParameterSetName = 'Run')][string]$Saves,
    # Settings of the mod to use instead of the ones in the folder "profile".
    [Parameter(ParameterSetName = 'Run')][Parameter(ParameterSetName = 'Next')][string]$Config,
    # Options of UEVR to use instead of the ones in the folder "profile".
    [Parameter(ParameterSetName = 'Run')][string]$UevrOptions,
    # What to list of the classes and objects of the game, in explore.txt. See
    # docs/mapa-do-jogo.md.
    [Parameter(ParameterSetName = 'Run')][Parameter(ParameterSetName = 'Next')][string]$Explore
)
$ErrorActionPreference = 'Stop'
# UEVR takes some 20 seconds to start, in which the game reaches the title.
if ($Without -eq 'uevr' -and -not $PSBoundParameters.ContainsKey('Settle')) { $Settle = 40 }
$root = Split-Path $PSScriptRoot
$build = Join-Path $root 'build'
$task = 'coc2018vr-game'
$session = Join-Path $env:LOCALAPPDATA 'CallOfCthulhu\coc2018vr-session'
$ready = Join-Path $session 'ready'

# The runner starts in another folder. A "\" at the end would escape the quote
# that closes the argument.
function Resolve-FullPath([string]$path) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($path).TrimEnd('\') }

function Get-SystemRuntime {
    foreach ($key in 'HKLM:\SOFTWARE\Khronos\OpenXR\1', 'HKCU:\SOFTWARE\Khronos\OpenXR\1') {
        (Get-ItemProperty $key -ErrorAction SilentlyContinue).ActiveRuntime
    }
}

# The build is not made again for a game that is open. One that is behind the
# sources would test something else.
function Assert-Built([string]$library, [string]$sources) {
    $newest = Get-ChildItem (Join-Path $root $sources) -Recurse -File | Sort-Object LastWriteTime | Select-Object -Last 1
    if (-not (Test-Path -LiteralPath $library) -or $newest.LastWriteTime -gt (Get-Item -LiteralPath $library).LastWriteTime) {
        throw "$sources changed after the build that the game has open. Close the game with -Close and open it again."
    }
}

$running = (Get-ScheduledTask $task -ErrorAction SilentlyContinue).State -eq 'Running'
if ($Next -or $Close) {
    if (-not $running) { throw 'There is no game kept open. Open one with -Script <script> -Keep.' }
    if (-not (Test-Path -LiteralPath $ready)) { throw 'The open game is in the middle of a script, or of a test without -Keep. Wait for it to end.' }
}
# Registering the task again would take it from the test that is using it.
elseif ($running -and (Test-Path -LiteralPath $ready)) {
    throw 'A test left the game open. If it is yours, use it with -Next -Script <script>, or close it with -Close. If not, wait: it closes by itself.'
}
elseif ($running) { throw 'Another test is running.' }
if ($Keep -and ($Quit -or $Without -eq 'uevr')) { throw '-Keep does not go with -Quit nor with -Without uevr.' }

$Game = Resolve-FullPath $Game
$Uevr = Resolve-FullPath $Uevr
$name = if ($Close) { 'close' } else { 'restore' }
if ($Script) {
    $Script = Resolve-FullPath $Script
    foreach ($path in $Script, $Game, $Uevr) { if (-not (Test-Path -LiteralPath $path)) { throw "Not found: $path" } }
    $name = [IO.Path]::GetFileNameWithoutExtension($Script)
}
# So that no test runs with an old plugin.
if (-not $Next -and -not $Close) { & (Join-Path $PSScriptRoot 'build.ps1') | Out-Null }
elseif ($Next) {
    Assert-Built (Join-Path $build 'coc2018vr.dll') 'plugin\src'
    Assert-Built (Join-Path $build 'coc2018vr_headset.dll') 'simulator\src'
}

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
elseif (-not $Close) {
    if (-not $Config) { $Config = Join-Path $root 'profile\coc2018vr.ini' }
    if (-not $UevrOptions) { $UevrOptions = Join-Path $root 'profile\config.txt' }
    $options.config = Resolve-FullPath $Config
    $options.'uevr-options' = Resolve-FullPath $UevrOptions
    foreach ($path in $options.config, $options.'uevr-options') { if (-not (Test-Path -LiteralPath $path)) { throw "Not found: $path" } }
}
if ($Quit) { $options.quit = $Quit }
if ($Keep) { $options.keep = $Idle * 60; $options.session = $session }
if ($Visible) { $options.visible = 1 }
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
$command = if ($Close) { @("out=$Out", 'close=1') }
elseif ($Next) { foreach ($key in 'out', 'script', 'explore', 'config', 'plugin', 'headset') { if ($options.$key) { "$key=$($options.$key)" } } }
$arguments = ($options.GetEnumerator() | ForEach-Object { "--$($_.Key) `"$($_.Value)`"" }) -join ' '

# The game needs the session of the user, which an agent may not be in, and a
# process that is not elevated, or OpenXR would start the runtime of the system.
# The runner does the whole test by itself: if this script is interrupted, the
# game still closes and the files are still put back.
$user = [Security.Principal.WindowsIdentity]::GetCurrent().Name
$settings = New-ScheduledTaskSettingsSet -Priority 6 -ExecutionTimeLimit (New-TimeSpan -Hours 3) `
    -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
$runtime = Get-SystemRuntime
if (-not $command) {
    Register-ScheduledTask $task -Force -Settings $settings `
        -Action (New-ScheduledTaskAction -Execute (Join-Path $build 'coc2018vr_runner.exe') -Argument $arguments) `
        -Principal (New-ScheduledTaskPrincipal -UserId $user -LogonType Interactive -RunLevel Limited) | Out-Null
}
try {
    if ($command) {
        # The runner takes the file as soon as it has this name. Without a BOM.
        $draft = Join-Path $session "next.$PID"
        [IO.File]::WriteAllLines($draft, [string[]]$command)
        Move-Item -LiteralPath $draft -Destination (Join-Path $session 'next.txt')
    } else { Start-ScheduledTask $task }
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
    # The runner of a game that stays open is the task.
    $stays = ($Keep -or $Next) -and (Get-ScheduledTask $task -ErrorAction SilentlyContinue).State -eq 'Running'
    if (-not $stays) { Unregister-ScheduledTask $task -Confirm:$false -ErrorAction SilentlyContinue }
}

Write-Output "Output: $Out"
if ("$(Get-SystemRuntime)" -ne "$runtime") { throw 'The OpenXR runtime of the system changed during the test.' }
if ($stays) { Write-Output 'The game is still open: use -Next -Script <script>, and -Close at the end.' }
if ($result -notmatch 'result: ok$') { throw "The test failed: $result" }
