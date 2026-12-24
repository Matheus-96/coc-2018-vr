# Builds the plugin and its tests into build\, with the Visual Studio tools
# already installed. Finds MSVC, CMake and Ninja by itself.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$build = Join-Path $root 'build'

function Import-BuildEnvironment {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'Visual Studio Build Tools not found. See docs/build.md.' }
    $vs = & $vswhere -latest -products * -property installationPath `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project
    if (-not $vs) { throw 'No Visual Studio with the x64 C++ tools and CMake. See docs/build.md.' }

    # VsDevCmd.bat complains when it cannot find vswhere.
    $env:PATH += ';' + (Split-Path $vswhere)
    $lines = & $env:ComSpec /d /c "`"$vs\Common7\Tools\VsDevCmd.bat`" -arch=x64 -host_arch=x64 -no_logo && set"
    if ($LASTEXITCODE -ne 0) { throw "VsDevCmd.bat failed with code $LASTEXITCODE." }
    foreach ($line in $lines) {
        if ($line -match '^([^=]+)=(.*)$') { Set-Item -LiteralPath "env:$($Matches[1])" -Value $Matches[2] }
    }
}

# Importing twice in the same session would keep growing PATH.
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64' -or @(Get-Command cl, cmake, ninja -ErrorAction SilentlyContinue).Count -lt 3) {
    Import-BuildEnvironment
}

# cl translates the text that tells Ninja which headers a file uses, and its
# accents change with the code page of the console. It has to be the same in
# every build, or Ninja stops noticing changes in headers. See CMakeLists.txt.
$codePage = [Console]::OutputEncoding
[Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
try {
    cmake -S $root -B $build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
    if ($LASTEXITCODE -ne 0) { throw "CMake failed with code $LASTEXITCODE." }
    cmake --build $build
    if ($LASTEXITCODE -ne 0) { throw "Build failed with code $LASTEXITCODE." }
} finally {
    [Console]::OutputEncoding = $codePage
}

Write-Output "Plugin: $(Join-Path $build 'coc2018vr.dll')"
