<#
.SYNOPSIS
    Windows build gate: configure, build (warnings are errors), run all tests.
.PARAMETER QtDir
    Qt 6 MSVC kit, e.g. C:\Qt\6.8.3\msvc2022_64 (the one OpenRGB is built with).
.PARAMETER Release
    Release build (default). -Release:$false builds Debug.
#>
[CmdletBinding()]
param(
    [string]$QtDir = $(if ($env:QT_DIR) { $env:QT_DIR } else { 'G:\_TEMP\Qt\6.8.3\msvc2022_64' }),
    [switch]$Release = $true,
    [string]$BuildDir = "$PSScriptRoot\..\build"
)
$ErrorActionPreference = 'Stop'
$root = Resolve-Path "$PSScriptRoot\.."
$type = if ($Release) { 'Release' } else { 'Debug' }

if (-not (Test-Path "$root\OpenRGB\OpenRGBPluginInterface.h")) {
    git -C $root submodule update --init
}

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$cmake = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$ctest = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe"
$ninjaDir = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"

# cmd expands %PATH% before vcvars64 runs, so extra PATH entries are set here instead.
$env:PATH = "$QtDir\bin;$ninjaDir;$env:PATH"
$steps = @(
    "`"$cmake`" -S `"$root`" -B `"$BuildDir`" -G Ninja -DCMAKE_BUILD_TYPE=$type -DCMAKE_PREFIX_PATH=`"$QtDir`"",
    "`"$cmake`" --build `"$BuildDir`"",
    "`"$ctest`" --test-dir `"$BuildDir`" --output-on-failure"
) -join ' && '

cmd /c "call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul 2>&1 && $steps"
if ($LASTEXITCODE) { throw "build gate failed ($LASTEXITCODE)" }
"Plugin: $(Resolve-Path "$BuildDir\OpenRGBHassPlugin.dll")"
