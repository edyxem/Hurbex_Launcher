# Runs the Hurbex benchmark and prints the result.
#   powershell -ExecutionPolicy Bypass -File bench/run.ps1            (debug build)
#   powershell -ExecutionPolicy Bypass -File bench/run.ps1 -Preset release
#   add -Showcase: the showcase games (real covers and banners) instead of the 50 demo games
# Build first (cmake --build --preset <preset>). The window opens for about 55 s:
# do not touch the mouse or the keyboard while it runs.
param([ValidateSet("debug", "release")] [string]$Preset = "debug", [switch]$Showcase)
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root "build\$Preset\src\app\hurbex.exe"
$results = Join-Path $PSScriptRoot "results"
if (-not (Test-Path $exe)) { throw "Not found: $exe. Build first: cmake --build --preset $Preset" }
if (Get-Process hurbex -ErrorAction SilentlyContinue) { throw "Hurbex is already open: close it first (one instance only)." }
New-Item -ItemType Directory -Force $results | Out-Null

$before = @(Get-ChildItem $results -Filter *.csv -ErrorAction SilentlyContinue | ForEach-Object FullName)
Write-Output "Benchmark running ($Preset build, about 55 s)..."
$library = if ($Showcase) { "--showcase" } else { "--demo" }
$process = Start-Process $exe -ArgumentList $library, "--bench", "--bench-out=$results" -PassThru
if (-not $process.WaitForExit(120000)) { $process.Kill(); throw "The benchmark did not finish in 2 minutes." }

$new = Get-ChildItem $results -Filter *.csv | Where-Object { $before -notcontains $_.FullName } |
    Sort-Object LastWriteTime | Select-Object -Last 1
if (-not $new) { throw "No result file was written in $results." }
Write-Output "Result: $($new.FullName)"
Import-Csv $new.FullName | Format-Table -AutoSize
