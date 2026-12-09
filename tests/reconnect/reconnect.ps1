# Reconnect test: ULANA (the fake ULANA) goes away while the game runs and comes back; the mod must survive, connect
# again on its own, and describe the game again (characters_update after each welcome).
#
#   powershell -ExecutionPolicy Bypass -File tests\reconnect\reconnect.ps1 -Mod build\scenario_tests.exe -FakeGame <fake_game.exe>
#
# Run by tools\build.ps1 -Reconnect. Exit code 0 = PASS.
param(
	[Parameter(Mandatory)] [string]$Mod,
	[Parameter(Mandatory)] [string]$FakeGame,
	[string]$Schemas = '',  # the protocol schemas the fake ULANA checks against (default: its own copy)
	[string]$Bridge = '',   # a folder: the file bridge instead of the WebSocket (when ULANA itself holds the port)
	[string]$Mingw = ''     # llvm-mingw's bin folder (the fake ULANA's runtime), when it is not on the PATH
)
$ErrorActionPreference = 'Stop'
if ($Mingw -and (Test-Path $Mingw)) { $env:PATH = "$Mingw;$env:PATH" }
$log = Join-Path $env:TEMP "ulana_reconnect_mod.log"
$fakeArgs = @('--as-ulana', '--quiet')
if ($Schemas) { $fakeArgs += @('--schemas', $Schemas) }
$modArgs = @('--soak', '30')
if ($Bridge) {
	$fakeArgs += @('--file', $Bridge)
	$modArgs += @('--file', $Bridge)
}

# The mod stays in game 30 s; ULANA is up for 8 s, killed, down for 4 s, then up again.
$modProc = Start-Process -FilePath $Mod -ArgumentList $modArgs -PassThru -NoNewWindow -RedirectStandardOutput $log
$null = $modProc.Handle  # keeps its exit code readable
$fake = Start-Process -FilePath $FakeGame -ArgumentList ($fakeArgs + @('--seconds', '60')) -PassThru -NoNewWindow -RedirectStandardOutput "$log.fake1"
Start-Sleep -Seconds 8
Stop-Process -Id $fake.Id -Force
Write-Output "fake ULANA killed"
Start-Sleep -Seconds 4
$fake2 = Start-Process -FilePath $FakeGame -ArgumentList ($fakeArgs + @('--seconds', '20')) -PassThru -NoNewWindow -RedirectStandardOutput "$log.fake2"
Write-Output "fake ULANA restarted"
if (-not $modProc.WaitForExit(40000)) { Stop-Process -Id $modProc.Id -Force; Write-Output "FAIL the mod hung"; exit 1 }
if (-not $fake2.WaitForExit(25000)) { Stop-Process -Id $fake2.Id -Force }
$lines = Get-Content $log
$lines | Where-Object { $_ -match '^(PASS|FAIL)|^summary|link:' } | ForEach-Object { Write-Output $_ }
$fakeLines = Get-Content "$log.fake2"
$fakeLines | Where-Object { $_ -match '^FAIL|^summary' } | ForEach-Object { Write-Output "  fake ULANA: $_" }
$ok = ($modProc.ExitCode -eq 0) -and -not ($fakeLines | Where-Object { $_ -match '^FAIL invalid' })
if ($ok) { Write-Output "PASS reconnect test"; exit 0 }
Write-Output "FAIL reconnect test"
exit 1
