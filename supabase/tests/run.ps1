# Tests the online rules (supabase/migrations) with several test players, on this PC only.
# A throw-away PostgreSQL server is started in a temporary folder, on a free local port: neither
# the real Supabase project nor a PostgreSQL already installed here is touched.
#   powershell -ExecutionPolicy Bypass -File supabase/tests/run.ps1
# Needs PostgreSQL (its programs only): https://www.postgresql.org/download/windows/
param([switch]$OpenTables) # also with the old default of Supabase: every table open to the API roles
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$bin = Get-ChildItem "$env:ProgramFiles\PostgreSQL\*\bin\initdb.exe" -ErrorAction SilentlyContinue |
    Sort-Object { [int]($_.Directory.Parent.Name) } | Select-Object -Last 1 | ForEach-Object { $_.DirectoryName }
if (-not $bin) { throw 'PostgreSQL is not installed (its programs initdb, pg_ctl and psql are needed).' }

$listener = New-Object System.Net.Sockets.TcpListener([System.Net.IPAddress]::Loopback, 0)
$listener.Start(); $port = $listener.LocalEndpoint.Port; $listener.Stop()
$data = Join-Path ([System.IO.Path]::GetTempPath()) ("hurbex-sql-" + [guid]::NewGuid().ToString('N'))
$env:PGCLIENTENCODING = 'UTF8'

function Invoke-Sql([string[]]$Files) {
    $list = @('-X', '-q', '-v', 'ON_ERROR_STOP=1', '-h', '127.0.0.1', '-p', $port, '-U', 'postgres', '-d', 'postgres')
    foreach ($f in $Files) { $list += @('-f', $f) }
    & "$bin\psql.exe" @list
    if ($LASTEXITCODE -ne 0) { throw "psql failed on: $($Files -join ', ')" }
}

$failed = 1
try {
    & "$bin\initdb.exe" -D $data -U postgres -A trust -E UTF8 --no-locale --no-sync | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'initdb failed' }
    # In a hidden window of its own: a server that shares our output would keep this script waiting.
    $start = Start-Process "$bin\pg_ctl.exe" -PassThru -WindowStyle Hidden -ArgumentList `
        "-D `"$data`" -l `"$data\server.log`" -w -t 20 -o `"-p $port -h 127.0.0.1 -F`" start"
    if (-not $start.WaitForExit(30000)) { throw 'the test server did not start in 30 s' }

    $files = @("$here\stub.sql")
    if ($OpenTables) { $files += "$here\open_tables.sql" }
    $files += Get-ChildItem "$here\..\migrations\*.sql" | Sort-Object Name | ForEach-Object { $_.FullName }
    $files += "$here\helpers.sql"
    $files += Get-ChildItem "$here\*.test.sql" | Sort-Object Name | ForEach-Object { $_.FullName }
    Invoke-Sql $files
    Invoke-Sql @("$here\report.sql")
    $failed = [int](& "$bin\psql.exe" -X -A -t -h 127.0.0.1 -p $port -U postgres -d postgres -c 'select count(*) from test.checks where not ok')
} finally {
    if (Test-Path "$data\postmaster.pid") { & "$bin\pg_ctl.exe" -D $data -m immediate stop | Out-Null }
    if (Test-Path $data) { Remove-Item -Recurse -Force $data -ErrorAction SilentlyContinue }
}
exit $failed
