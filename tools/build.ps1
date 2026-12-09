# The single entry point: builds, tests and packages ULANA for Oblivion.
#
#   powershell -ExecutionPolicy Bypass -File tools\build.ps1                build + unit tests (default)
#   tools\build.ps1 -Test                    build + unit tests + scenario test against the fake ULANA
#   tools\build.ps1 -Reconnect               + the reconnect test (fake ULANA killed and restarted)
#   tools\build.ps1 -Package                 build, test, ULANA.esp, then dist\*.zip
#   tools\build.ps1 -Clean                   wipe build\ first
#
# Machine paths, none of them stored in the repository. Each comes from its parameter, else its environment
# variable, else tools\build.local.ps1 (git-ignored; copy tools\build.local.example.ps1), which sets the variables:
#   -ObseSource  OBSE_SOURCE_DIR  xOBSE's source folder (the game's classes; required)
#   -Ulana       ULANA_REPO       the ULANA repository (fake_game.exe for the scenario and reconnect tests)
#   -Tools       ULANA_TOOLS      a folder holding CMake_64\bin and Ninja, when they are not on the PATH (optional)
#   -Mingw       ULANA_MINGW      llvm-mingw's bin folder, the fake ULANA's runtime, when not on the PATH (optional)
param(
	[switch]$Clean,
	[switch]$Test,
	[switch]$Reconnect,
	[switch]$Package,
	[string]$ObseSource,
	[string]$Ulana,
	[string]$Tools,
	[string]$Mingw
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$local = Join-Path $PSScriptRoot "build.local.ps1"
if (Test-Path $local) { . $local }
if (-not $ObseSource) { $ObseSource = $env:OBSE_SOURCE_DIR }
if (-not $Ulana) { $Ulana = $env:ULANA_REPO }
if (-not $Tools) { $Tools = $env:ULANA_TOOLS }
if (-not $Mingw) { $Mingw = $env:ULANA_MINGW }
if (-not $ObseSource) { Write-Output "FAIL xOBSE source folder unknown: pass -ObseSource or set OBSE_SOURCE_DIR"; exit 1 }
Set-Location $root
$build = Join-Path $root "build"
$fakeGame = if ($Ulana) { Join-Path $Ulana "build\bench\tools\fake_game.exe" } else { "" }
$schemas = if ($Ulana) { Join-Path $Ulana "protocol\schemas" } else { "" }  # the source of truth (the bench build's copy can be stale)
if ($schemas) { $env:ULANA_SCHEMAS = $schemas }  # the unit tests check every message against them

function Step($name) { Write-Output "==== $name" }
function Fail($what) { Write-Output "FAIL $what"; exit 1 }

# ---- the plugin and the tests (MSVC x86 in a VS developer shell: Oblivion is a 32-bit game) ----
function Build-Native {
	Step "plugin and tests"
	$installer = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"
	$env:PATH = "$installer;$env:PATH"
	$vs = & "$installer\vswhere.exe" -latest -products * -property installationPath
	Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
	Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x86 -host_arch=x64' | Out-Null
	if ($Tools) {
		foreach ($dir in @("$Tools\CMake_64\bin", "$Tools\Ninja")) {
			if (Test-Path $dir) { $env:PATH = "$dir;$env:PATH" }
		}
	}
	Set-Location $root
	if ($Clean -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }
	$obse = $ObseSource -replace '\\', '/'
	cmd /c "cmake --preset release -DOBSE_SOURCE_DIR=`"$obse`" 2>&1"
	if ($LASTEXITCODE) { Fail "cmake configure" }
	cmd /c "cmake --build --preset release 2>&1"
	if ($LASTEXITCODE) { Fail "build" }
}

function Test-Unit {
	Step "unit tests"
	& "$build\unit_tests.exe"
	if ($LASTEXITCODE) { Fail "unit tests" }
}

# With ULANA itself running, its WebSocket port is taken (the SDK has no port setting): the tests then use the
# file bridge in a folder of their own. Empty: the WebSocket transport.
function Get-TestBridge {
	if (-not (Get-Process -Name ULANA -ErrorAction SilentlyContinue)) { return "" }
	$dir = Join-Path $build "bridge"
	if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
	New-Item -ItemType Directory -Force $dir | Out-Null
	Write-Host "  ULANA is running: the tests use the file bridge ($dir)"
	return $dir
}

# Runs a mod program against the fake ULANA (which checks every message against the schemas).
function Invoke-WithFakeUlana([string]$mod, [string[]]$modArgs, [int]$seconds) {
	if (-not $Ulana) { Fail "ULANA repository unknown: pass -Ulana or set ULANA_REPO" }
	if (-not (Test-Path $fakeGame)) { Fail "fake ULANA not found: $fakeGame (build ULANA's bench preset)" }
	if ($Mingw -and (Test-Path $Mingw)) { $env:PATH = "$Mingw;$env:PATH" }
	$log = Join-Path $build "fake_ulana.log"
	$fakeArgs = @('--as-ulana', '--quiet', '--seconds', "$seconds", '--schemas', $schemas)
	$bridge = Get-TestBridge
	if ($bridge) {
		$fakeArgs += @('--file', $bridge)
		$modArgs = @($modArgs) + @('--file', $bridge)
	}
	$fake = Start-Process -FilePath $fakeGame -ArgumentList $fakeArgs -PassThru -NoNewWindow -RedirectStandardOutput $log
	$null = $fake.Handle
	Start-Sleep -Milliseconds 800
	if ($modArgs.Count -gt 0) {
		$p = Start-Process -FilePath $mod -ArgumentList $modArgs -PassThru -NoNewWindow
	} else {
		$p = Start-Process -FilePath $mod -PassThru -NoNewWindow
	}
	$null = $p.Handle  # keeps its exit code readable
	$p.WaitForExit()
	if (-not $fake.WaitForExit(($seconds + 5) * 1000)) { Stop-Process -Id $fake.Id -Force }
	$lines = Get-Content $log
	# Write-Host: anything written to the output stream would become part of the return value.
	$lines | Where-Object { $_ -match '^FAIL|^summary' } | ForEach-Object { Write-Host "  fake ULANA: $_" }
	$fakeOk = [bool]($lines | Where-Object { $_ -eq 'PASS fake ULANA run' })
	return ($fakeOk -and $p.ExitCode -eq 0)
}

function Test-Scenario {
	Step "scenario test (fake ULANA, schema checks)"
	if (-not (Invoke-WithFakeUlana "$build\scenario_tests.exe" @() 45)) { Fail "scenario test" }
	Write-Output "PASS scenario test"
}

function Test-Reconnect {
	Step "reconnect test"
	$bridge = Get-TestBridge
	if (-not $Ulana) { Fail "ULANA repository unknown: pass -Ulana or set ULANA_REPO" }
	$testArgs = @('-Mod', "$build\scenario_tests.exe", '-FakeGame', $fakeGame, '-Schemas', $schemas)
	if ($Mingw) { $testArgs += @('-Mingw', $Mingw) }
	if ($bridge) { $testArgs += @('-Bridge', $bridge) }
	& powershell -NoProfile -ExecutionPolicy Bypass -File "$root\tests\reconnect\reconnect.ps1" @testArgs
	if ($LASTEXITCODE) { Fail "reconnect test" }
}

# ---- game data: ULANA.esp (the lesser powers) ----
function Build-Esp {
	Step "ULANA.esp"
	$out = Join-Path $build "plugin"
	New-Item -ItemType Directory -Force $out | Out-Null
	python (Join-Path $root "tools\make_esp.py") (Join-Path $out "ULANA.esp")
	if ($LASTEXITCODE) { Fail "ULANA.esp" }
}

Build-Native
Test-Unit
if ($Test -or $Reconnect -or $Package) { Test-Scenario }
if ($Reconnect) { Test-Reconnect }
if ($Package) {
	Build-Esp
	Step "package"
	$version = (Select-String -Path (Join-Path $root "CMakeLists.txt") -Pattern 'project\(ULANA VERSION ([0-9.]+)').Matches[0].Groups[1].Value
	python (Join-Path $root "tools\package.py") $version
	if ($LASTEXITCODE) { Fail "package" }
}
Write-Output "PASS build"
exit 0
