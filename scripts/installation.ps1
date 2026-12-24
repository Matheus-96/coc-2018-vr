# What install.ps1 and uninstall.ps1 share: where things go, and the record of
# what was installed. A file of the player only changes after its copy and the
# record are on the disk, so both can be run again if they are interrupted.
$ErrorActionPreference = 'Stop'

$installed = Join-Path $env:APPDATA 'UnrealVRMod\CallOfCthulhu' # the profile of UEVR for the game
$backup = Join-Path $installed 'coc2018vr-backup'
$record = Join-Path $backup 'installed.json'

function Assert-GameClosed([string]$process) {
    if (Get-Process -Name $process -ErrorAction SilentlyContinue) { throw 'The game is open. Close it first.' }
    # The test puts the profile back at its end, over what is done now.
    if (Test-Path -LiteralPath (Join-Path $env:LOCALAPPDATA 'CallOfCthulhu\coc2018vr-backup')) {
        throw 'A test of the mod is running, or did not end. Wait for it, or run scripts\game.ps1 -Restore.'
    }
}

function Get-Hash([string]$path) { if (Test-Path -LiteralPath $path -PathType Leaf) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash } }

function New-Folder([string]$path) { if (-not (Test-Path -LiteralPath $path)) { New-Item -ItemType Directory -Path $path | Out-Null } }

function Copy-Checked([string]$from, [string]$to) {
    New-Folder (Split-Path $to)
    Copy-Item -LiteralPath $from -Destination $to -Force
    if ((Get-Hash $from) -ne (Get-Hash $to)) { throw "Not copied correctly: $to" }
}

# files: path, hash (as installed, or null if that did not end) and original
# (whether the player had one). folders: the ones that did not exist, "" is the
# profile itself.
function Read-Record {
    if (-not (Test-Path -LiteralPath $backup)) { return $null }
    if (-not (Test-Path -LiteralPath $record)) { throw "There is a backup without its record in $backup. Look at it before going on." }
    $read = Get-Content -LiteralPath $record -Raw -Encoding UTF8 | ConvertFrom-Json
    [pscustomobject]@{ files = @($read.files); folders = @($read.folders) }
}

function Save-Record($content, [string]$path = $record) {
    # Never half written: the old one stays until the new one is complete.
    [IO.File]::WriteAllText("$path.new", (ConvertTo-Json $content -Depth 4))
    Move-Item -LiteralPath "$path.new" -Destination $path -Force
}

function Get-Original([string]$path) { Join-Path (Join-Path $backup 'files') $path }

function Undo-File($file) {
    $live = Join-Path $installed $file.path
    if ($file.original) { Copy-Checked (Get-Original $file.path) $live }
    elseif (Test-Path -LiteralPath $live) { Remove-Item -LiteralPath $live -Force }
}
