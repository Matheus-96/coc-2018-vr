# Removes what install.ps1 installed and puts back what was there before.
# Nothing else in the profile of UEVR changes. See docs/como-jogar.md.
param([string]$GameProcess = 'CallOfCthulhu')
. (Join-Path $PSScriptRoot 'installation.ps1')

$state = Read-Record
if (-not $state) {
    Write-Output 'The mod is not installed.'
    return
}
Assert-GameClosed $GameProcess
foreach ($file in $state.files) { Undo-File $file }
# Everything is back. With another name, what is left of it is not a record.
if (Test-Path -LiteralPath "$backup.new") { Remove-Item -LiteralPath "$backup.new" -Recurse -Force }
Move-Item -LiteralPath $backup -Destination "$backup.new"
Remove-Item -LiteralPath "$backup.new" -Recurse -Force
# Longest first, so that a folder comes after the ones in it. UEVR may have put
# files of its own there.
foreach ($folder in $state.folders | Sort-Object Length -Descending) {
    $path = (Join-Path $installed $folder).TrimEnd('\')
    if ((Test-Path -LiteralPath $path) -and -not (Get-ChildItem -LiteralPath $path -Force)) { Remove-Item -LiteralPath $path }
}
Write-Output "Removed from $installed"
foreach ($file in $state.files) { Write-Output "  $($file.path)$(if ($file.original) { ', the earlier one is back' })" }
