<#
    build.ps1 - build libredwg (if needed), build this example, and run it.

    Usage:
      powershell -ExecutionPolicy Bypass -File build.ps1
      powershell -ExecutionPolicy Bypass -File build.ps1 -RebuildLibredwg
      powershell -ExecutionPolicy Bypass -File build.ps1 -Clean
      powershell -ExecutionPolicy Bypass -File build.ps1 -OutFile my.dwg

    Options:
      -LibreDwgRoot     libredwg build dir to use or create
                        (default: <libredwg source>/.build-ninja)
      -RebuildLibredwg  reconfigure and rebuild libredwg even if it is built
      -Clean            delete this example's build dir first
      -OutFile          name of the DWG to create (default: example.dwg)

    Needs: Visual Studio 2022 with the C++ tools, CMake, and Ninja
           (the Ninja shipped with Visual Studio is used automatically).
#>
[CmdletBinding ()]
param(
    [string]$LibreDwgRoot = '',
    [switch]$RebuildLibredwg,
    [switch]$Clean,
    [string]$OutFile = 'example.dwg'
)

$ErrorActionPreference = 'Stop'

# ($PSScriptRoot is not set while param defaults are evaluated on PS 5.1,
#  so the default location is resolved here instead.)
$repoRoot = Split-Path -Parent $PSScriptRoot
$exampleBuild = Join-Path $PSScriptRoot 'build'
if (-not $LibreDwgRoot) {
    $LibreDwgRoot = Join-Path $repoRoot '.build-ninja'
}
$LibreDwgRoot = [System.IO.Path]::GetFullPath($LibreDwgRoot)

function Find-VcVars64 {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
            -property installationPath
        if ($vs) {
            $bat = Join-Path $vs.Trim() 'VC\Auxiliary\Build\vcvars64.bat'
            if (Test-Path $bat) { return $bat }
        }
    }
    foreach ($vs in @("$env:ProgramFiles\Microsoft Visual Studio\2022\Community",
                      "$env:ProgramFiles\Microsoft Visual Studio\2022\Professional",
                      "$env:ProgramFiles\Microsoft Visual Studio\2022\Enterprise")) {
        $bat = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
        if (Test-Path $bat) { return $bat }
    }
    throw 'vcvars64.bat not found: install the Visual Studio C++ tools'
}

function Import-VcEnv([string]$vcvars) {
    # vcvars64.bat sets INCLUDE/LIB/PATH for cl.exe; copy them into this session.
    cmd /c "`"$vcvars`" >nul 2>&1 && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') {
            Set-Item -Path ("env:" + $matches[1]) -Value $matches[2] -ErrorAction SilentlyContinue
        }
    }
}

function Find-Ninja {
    $cmd = Get-Command ninja -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -property installationPath
        if ($vs) {
            $ninja = Join-Path $vs.Trim() 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
            if (Test-Path $ninja) { return $ninja }
        }
    }
    throw 'ninja.exe not found: install Ninja, or use the one shipped with Visual Studio'
}

function Invoke-Checked([string]$what, [scriptblock]$block) {
    Write-Host "==> $what" -ForegroundColor Cyan
    & $block
    if ($LASTEXITCODE) { throw "$what failed (exit $LASTEXITCODE)" }
}

$vcvars = Find-VcVars64
$ninja = Find-Ninja
Import-VcEnv $vcvars
Write-Host "==> using cl: $((Get-Command cl).Source)"
Write-Host "==> using ninja: $ninja"

# 1. libredwg itself. It must be built with write support, which is the
#    default (LIBREDWG_DISABLE_WRITE=OFF).
$libBuilt = (Test-Path (Join-Path $LibreDwgRoot 'libredwg.lib')) -and `
            (Test-Path (Join-Path $LibreDwgRoot 'libredwg.dll'))
if ($RebuildLibredwg -or -not $libBuilt) {
    Invoke-Checked "configuring libredwg in $LibreDwgRoot" {
        cmake -S $repoRoot -B $LibreDwgRoot -G Ninja `
            -DCMAKE_MAKE_PROGRAM="$ninja" -DCMAKE_BUILD_TYPE=Release
    }
    Invoke-Checked 'building libredwg' {
        cmake --build $LibreDwgRoot --target libredwg dwgread
    }
}
else {
    Write-Host "==> reusing the libredwg build in $LibreDwgRoot" -ForegroundColor Cyan
}

# 2. This example.
if ($Clean -and (Test-Path $exampleBuild)) {
    # only the CMake/Ninja artefacts - never the .dwg files, example_src.dwg
    # may well be the drawing you want to rewrite.
    Get-ChildItem $exampleBuild -Force | Where-Object {
        $_.Name -notlike '*.dwg' -and $_.Name -notlike '*.log'
    } | Remove-Item -Recurse -Force
}
Invoke-Checked 'configuring dwgwrite_example' {
    cmake -S $PSScriptRoot -B $exampleBuild -G Ninja `
        -DCMAKE_MAKE_PROGRAM="$ninja" -DCMAKE_BUILD_TYPE=Release `
        -DLIBREDWG_ROOT="$LibreDwgRoot"
}
Invoke-Checked 'building the examples' {
    cmake --build $exampleBuild
}

function Test-With-Dwgread([string]$file) {
    $dwgread = Join-Path $LibreDwgRoot 'dwgread.exe'
    if (-not (Test-Path $dwgread)) { return }
    Write-Host "==> checking $(Split-Path -Leaf $file) with dwgread" -ForegroundColor Cyan
    # dwgread prints its verdict ("SUCCESS") to stderr, which PS 5.1 would
    # turn into a terminating error, so let cmd do the redirection.
    $log = Join-Path $exampleBuild 'dwgread.log'
    cmd /c "`"$dwgread`" `"$file`" > `"$log`" 2>&1"
    $rc = $LASTEXITCODE
    $all = @(Get-Content $log -ErrorAction SilentlyContinue)
    $warnings = @($all | Where-Object { $_ -match '^\s*Warning' })
    if ($warnings.Count) {
        Write-Host "    $($warnings.Count) read warnings, e.g.:"
        $warnings | Select-Object -First 2 | ForEach-Object { Write-Host "      $_" }
    }
    $all | Where-Object { $_ -match 'SUCCESS|^ERROR' } | Select-Object -Last 5 |
        ForEach-Object { Write-Host "    $_" }
    if ($rc) { Write-Warning "dwgread.exe exited with $rc" }
}

# 3. Run the writer: creates the DWG, then reads it back and checks it.
Push-Location $exampleBuild
try {
    Invoke-Checked "running dwgwrite_example $OutFile" {
        & (Join-Path $exampleBuild 'dwgwrite_example.exe') $OutFile
    }
    $dwg = Join-Path $exampleBuild $OutFile
    Write-Host "==> wrote $dwg ($((Get-Item $dwg).Length) bytes)" -ForegroundColor Green
    Test-With-Dwgread $dwg

    # 4. Run the rewriter: decode a DWG and encode it into a new one.
    #    Its input is <build>/example_src.dwg when present (put your own
    #    drawing there), else the file we just wrote.
    $src = Join-Path $exampleBuild 'example_src.dwg'
    if (-not (Test-Path $src)) { $src = $dwg }
    $dst = Join-Path $exampleBuild 'example_dst.dwg'
    Invoke-Checked "running dwgrewrite_example" {
        & (Join-Path $exampleBuild 'dwgrewrite_example.exe') $src $dst
    }
    Write-Host "==> wrote $dst ($((Get-Item $dst).Length) bytes)" -ForegroundColor Green
    Test-With-Dwgread $dst
}
finally {
    Pop-Location
}
