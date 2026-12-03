# Builds the drawing app with CMake using a Visual Studio generator.
# This script is invoked by drawing_app.vcxproj, but can also be run by hand.

[CmdletBinding()]
param(
    [ValidateSet('Build', 'Rebuild', 'Clean')]
    [string]$Action = 'Build',

    [ValidateSet('Debug', 'Release', 'RelWithDebInfo', 'MinSizeRel')]
    [string]$Configuration = 'Debug',

    [ValidateSet('x64', 'Win32', 'ARM64')]
    [string]$Platform = 'x64',

    # Optional override, e.g. "Visual Studio 17 2022".
    [string]$Generator
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'build-vs'

function Get-VsWherePath {
    $programFilesX86 = ${env:ProgramFiles(x86)}
    if ($programFilesX86) {
        $vswhere = Join-Path $programFilesX86 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (Test-Path $vswhere) {
            return $vswhere
        }
    }

    return $null
}

function Get-CMakeVersion {
    param([string]$CMakePath)

    try {
        $line = & $CMakePath --version | Select-Object -First 1
        if ($line -match '(\d+)\.(\d+)\.(\d+)') {
            return [version]("{0}.{1}.{2}" -f $matches[1], $matches[2], $matches[3])
        }
    }
    catch {
        # Ignore broken candidates and let the caller try the next one.
    }

    return [version]'0.0.0'
}

function Find-CMake {
    $candidates = @()

    $cmakeInPath = Get-Command 'cmake.exe' -ErrorAction SilentlyContinue
    if ($cmakeInPath) {
        $candidates += $cmakeInPath.Source
    }

    if ($env:VSINSTALLDIR) {
        $candidates += Join-Path $env:VSINSTALLDIR 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    }

    $vswhere = Get-VsWherePath
    if ($vswhere) {
        $installations = & $vswhere -products * -property installationPath
        foreach ($installation in $installations) {
            $candidates += Join-Path $installation 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
        }
    }

    $best = $null
    $bestVersion = [version]'0.0.0'
    foreach ($candidate in ($candidates | Select-Object -Unique)) {
        if (-not $candidate -or -not (Test-Path $candidate)) {
            continue
        }

        $version = Get-CMakeVersion -CMakePath $candidate
        if ($version -gt $bestVersion) {
            $best = $candidate
            $bestVersion = $version
        }
    }

    if ($best) {
        return $best
    }

    throw 'Could not find cmake.exe. Install CMake or the Visual Studio C++ CMake tools.'
}

function Get-VisualStudioGenerator {
    param([string]$CMake)

    $help = & $CMake --help
    $helpText = $help -join "`n"

    # Prefer the generator that matches the installed Visual Studio, so we do
    # not pick a newer generator that CMake knows about but VS does not have.
    $vswhere = Get-VsWherePath
    if ($vswhere) {
        $version = & $vswhere -latest -products * -property installationVersion
        if ($version) {
            $major = [int]($version.ToString().Split('.')[0])
            $years = @{ 15 = '2017'; 16 = '2019'; 17 = '2022'; 18 = '2026' }
            if ($years.ContainsKey($major)) {
                $candidate = "Visual Studio $major $($years[$major])"
                if ($helpText -match [regex]::Escape($candidate)) {
                    return $candidate
                }
            }
        }
    }

    # Fall back to the newest Visual Studio generator listed by CMake.
    $found = [regex]::Matches($helpText, 'Visual Studio \d+ \d{4}')
    if ($found.Count -gt 0) {
        return $found[0].Value
    }

    return 'Visual Studio 17 2022'
}

$cmake = Find-CMake
if (-not $Generator) {
    $Generator = Get-VisualStudioGenerator -CMake $cmake
}

$requiredFiles = @(
    'external\sdl3\CMakeLists.txt',
    'external\imgui\imgui.cpp',
    'external\glaze\CMakeLists.txt',
    'external\miniz\CMakeLists.txt',
    'external\nativefiledialog-extended\CMakeLists.txt',
    'external\uuid_v4\CMakeLists.txt'
)
foreach ($requiredFile in $requiredFiles) {
    if (-not (Test-Path (Join-Path $root $requiredFile))) {
        throw "Missing dependency '$requiredFile'. Run: git submodule update --init --recursive"
    }
}

if ($Action -eq 'Clean' -or $Action -eq 'Rebuild') {
    if (Test-Path $buildDir) {
        Remove-Item -Path $buildDir -Recurse -Force
    }
}
if ($Action -eq 'Clean') {
    exit 0
}

Write-Host "Configuring drawing_app with $Generator ($Platform, $Configuration)..." -ForegroundColor Cyan
& $cmake -S $root -B $buildDir -G $Generator -A $Platform
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

Write-Host 'Building drawing_app...' -ForegroundColor Cyan
& $cmake --build $buildDir --config $Configuration --parallel
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

$exe = Join-Path $buildDir "bin\$Configuration\drawing_app.exe"
if (-not (Test-Path $exe)) {
    throw "Build finished, but $exe was not produced."
}

Write-Host "Built $exe" -ForegroundColor Green
