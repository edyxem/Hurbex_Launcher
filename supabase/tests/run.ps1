# Tests the online rules (supabase/migrations) with several test players, on this PC only.
# A throw-away PostgreSQL server is started in a temporary folder, on a free local port: neither
# the real Supabase project nor a PostgreSQL already installed here is touched.
#   powershell -ExecutionPolicy Bypass -File supabase/tests/run.ps1
# The tests are played twice, at the same time: in a database where new tables are closed to the
# players, and in one where they are open (older Supabase projects do so, see open_tables.sql).
#
#   ... run.ps1 -Serve 54400
# No test: keeps the server on, with a small imitation of Supabase in front of it (server.mjs), so
# that several Hurbex can talk to each other on this PC (docs/development.md). Enter stops it.
# Needs PostgreSQL (its programs only): https://www.postgresql.org/download/windows/
param([int]$Serve = 0)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$bin = Get-ChildItem "$env:ProgramFiles\PostgreSQL\*\bin\initdb.exe" -ErrorAction SilentlyContinue |
    Sort-Object { [int]($_.Directory.Parent.Name) } | Select-Object -Last 1 | ForEach-Object { $_.DirectoryName }
if (-not $bin) { throw 'PostgreSQL is not installed (its programs initdb, pg_ctl and psql are needed).' }

$listener = New-Object System.Net.Sockets.TcpListener([System.Net.IPAddress]::Loopback, 0)
$listener.Start(); $port = $listener.LocalEndpoint.Port; $listener.Stop()
$data = Join-Path ([System.IO.Path]::GetTempPath()) ("hurbex-sql-" + [guid]::NewGuid().ToString('N'))
$env:PGCLIENTENCODING = 'UTF8'
$to = @('-X', '-q', '-h', '127.0.0.1', '-p', $port, '-U', 'postgres')

# Runs these files in a database, in a program of its own; gives the program.
function Start-Files([string]$Database, [string[]]$Files) {
    $list = $to + @('-v', 'ON_ERROR_STOP=1', '-d', $Database)
    foreach ($f in $Files) { $list += @('-f', "`"$f`"") }
    $p = Start-Process "$bin\psql.exe" -PassThru -WindowStyle Hidden -ArgumentList $list `
        -RedirectStandardOutput "$data\$Database.out" -RedirectStandardError "$data\$Database.err"
    $null = $p.Handle # otherwise its exit code is lost
    return $p
}
function Wait-Files($Program, [string]$Database) {
    $Program.WaitForExit()
    Get-Content "$data\$Database.err" -Encoding UTF8 | Where-Object { $_ -match 'ERROR|LINE|FATAL' } | Out-Host
    if ($Program.ExitCode -ne 0) { throw "psql failed in the database '$Database'" }
}
function Get-Sql([string]$Filter) { Get-ChildItem $Filter | Sort-Object Name | ForEach-Object { $_.FullName } }

$failed = 1
try {
    & "$bin\initdb.exe" -D $data -U postgres -A trust -E UTF8 --no-locale --no-sync | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'initdb failed' }
    # In a hidden window of its own: a server that shares our output would keep this script waiting.
    $start = Start-Process "$bin\pg_ctl.exe" -PassThru -WindowStyle Hidden -ArgumentList `
        "-D `"$data`" -l `"$data\server.log`" -w -t 20 -o `"-p $port -h 127.0.0.1 -F`" start"
    if (-not $start.WaitForExit(30000)) { throw 'the test server did not start in 30 s' }

    $migrations = Get-Sql "$here\..\migrations\*.sql"
    if ($Serve -gt 0) {
        Wait-Files (Start-Files 'postgres' (@("$here\stub.sql") + $migrations)) 'postgres'
        & node "$here\server.mjs" $Serve "$bin\psql.exe" $port
        $failed = 0
    } else {
        $tests = @("$here\helpers.sql") + (Get-Sql "$here\*.test.sql") + "$here\report.sql"
        Wait-Files (Start-Files 'postgres' @("$here\stub.sql")) 'postgres' # the roles, once
        & "$bin\psql.exe" @to -d postgres -c 'create database closed template template0' -c 'create database opened template template0'
        $runs = @{
            closed = Start-Files 'closed' (@("$here\stub.sql") + $migrations + $tests)
            opened = Start-Files 'opened' (@("$here\stub.sql", "$here\open_tables.sql") + $migrations + $tests)
        }
        $failed = 0
        foreach ($name in $runs.Keys) {
            Wait-Files $runs[$name] $name
            Write-Host "---- new tables $name to the players ----"
            Get-Content "$data\$name.out" -Encoding UTF8 | Out-Host
            $failed += [int](& "$bin\psql.exe" @to -A -t -d $name -c 'select count(*) from test.checks where not ok')
        }
    }
} finally {
    if (Test-Path "$data\postmaster.pid") { & "$bin\pg_ctl.exe" -D $data -m immediate stop | Out-Null }
    if (Test-Path $data) { Remove-Item -Recurse -Force $data -ErrorAction SilentlyContinue }
}
exit $failed
