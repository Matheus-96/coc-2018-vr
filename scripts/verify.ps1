# Builds everything and runs every test that does not need the game.
# Ends with a non-zero exit code on any failure.
$ErrorActionPreference = 'Stop'

# Also leaves ctest in the PATH of this process.
& (Join-Path $PSScriptRoot 'build.ps1')

ctest --test-dir (Join-Path (Split-Path $PSScriptRoot) 'build') --output-on-failure --no-tests=error --timeout 60
if ($LASTEXITCODE -ne 0) { throw "Tests failed with code $LASTEXITCODE." }

Write-Output 'verify: OK'
