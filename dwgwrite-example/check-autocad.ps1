<#
    check-autocad.ps1 - open a DWG with AutoCAD's core console and AUDIT it.

    Reports whether AutoCAD can open the drawing without repairing it, i.e.
    without the "已修复图形文件 / Drawing file was repaired" dialog.

    Two independent checks:
      1. repair messages in the log - the "unread objects from entity lists",
         "Color Out of Range", "not in range" and "polyline without vertices"
         ones. The first three are always English, even in a localised
         AutoCAD; the others are matched in English and Chinese.
      2. the error counters of the AUDIT command itself, parsed as plain
         numbers, so this part does not depend on the UI language at all.

    Usage:
      powershell -ExecutionPolicy Bypass -File check-autocad.ps1
      powershell -ExecutionPolicy Bypass -File check-autocad.ps1 -Dwg other.dwg

    Needs AutoCAD installed (accoreconsole.exe); it is found automatically.
#>
[CmdletBinding ()]
param(
    [string]$Dwg = '',
    [string]$Acad = ''
)

$ErrorActionPreference = 'Stop'

if (-not $Dwg) {
    $Dwg = Join-Path $PSScriptRoot 'build\example.dwg'
}
$Dwg = [System.IO.Path]::GetFullPath($Dwg)
if (-not (Test-Path $Dwg)) { throw "no such file: $Dwg" }

if (-not $Acad) {
    $candidates = @()
    foreach ($root in @("$env:ProgramFiles\Autodesk", "${env:ProgramFiles(x86)}\Autodesk")) {
        if (Test-Path $root) {
            $candidates += Get-ChildItem $root -Directory -ErrorAction SilentlyContinue |
                ForEach-Object { Join-Path $_.FullName 'accoreconsole.exe' } |
                Where-Object { Test-Path $_ }
        }
    }
    if (-not $candidates) { throw 'accoreconsole.exe not found: is AutoCAD installed?' }
    $Acad = @($candidates | Sort-Object -Descending)[0]
}
Write-Host "==> $Acad" -ForegroundColor Cyan
Write-Host "==> auditing $Dwg" -ForegroundColor Cyan

$scr = Join-Path $env:TEMP 'dsh-autocad-audit.scr'
$log = Join-Path $env:TEMP 'dsh-autocad-audit.log'
Set-Content -Path $scr -Value "AUDIT`r`nY`r`n" -NoNewline -Encoding ASCII
Remove-Item $log -ErrorAction SilentlyContinue
# accoreconsole reports on stderr as well as stdout, and writes UTF-16
cmd /c "`"$Acad`" /i `"$Dwg`" /s `"$scr`" > `"$log`" 2>&1"

$lines = @(Get-Content $log -Encoding Unicode -ErrorAction SilentlyContinue |
    ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' })

# 1. repair messages
$patterns = @(
    'unread objects from entity lists',
    'Color Out of Range',
    'not in range',
    'added two vertices',      # 2D polyline without vertices
    ([char]0x589E + [char]0x52A0 + [char]0x4E24 + [char]0x4E2A + [char]0x9876 + [char]0x70B9)
)
$repairs = @($lines | Where-Object {
    $line = $_
    ($patterns | Where-Object { $line -like "*$_*" }).Count -gt 0
})

# 2. AUDIT's own error counters: the last line carrying two numbers
$summary = ''
$found = -1
foreach ($line in $lines) {
    $nums = @([regex]::Matches($line, '\d+') | ForEach-Object { [int]$_.Value })
    if ($nums.Count -ge 2 -and $line -match '错误|error') { $summary = $line; $found = $nums[0] }
}
if ($found -lt 0) {
    foreach ($line in $lines) {
        $nums = @([regex]::Matches($line, '\d+') | ForEach-Object { [int]$_.Value })
        if ($nums.Count -ge 2) { $summary = $line; $found = $nums[0] }
    }
}

Write-Host ''
if ($repairs.Count -gt 0) {
    Write-Warning 'AutoCAD repaired this file while opening it:'
    $repairs | ForEach-Object { $_ -replace '\([0-9A-Fa-f]+\)', '(handle)' } |
        Group-Object | Sort-Object Count -Descending | Select-Object -First 5 |
        ForEach-Object { Write-Warning ("  {0}x {1}" -f $_.Count, $_.Name) }
    Write-Warning 'the "Drawing file was repaired" dialog will show up on open'
    exit 1
}
if ($found -gt 0) {
    Write-Warning "AutoCAD opened it, but AUDIT still finds $found error(s): $summary"
    exit 1
}
if ($found -lt 0) {
    Write-Warning 'could not find the AUDIT summary in the log'
    exit 1
}
Write-Host "OK: AutoCAD opened it without repairing anything ($summary)" -ForegroundColor Green
exit 0
