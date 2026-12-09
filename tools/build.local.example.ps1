# Copy to tools\build.local.ps1 (git-ignored) and set this machine's paths; tools\build.ps1 reads it.
# Each line only fills a variable that is still empty; build.ps1's parameters win over all of them.
if (-not $env:OBSE_SOURCE_DIR) { $env:OBSE_SOURCE_DIR = 'X:\path\to\xOBSE\src' }  # holds common\ and obse\
if (-not $env:ULANA_REPO)      { $env:ULANA_REPO      = 'X:\path\to\ULANA' }      # for -Test, -Reconnect, -Package
# if (-not $env:ULANA_TOOLS)   { $env:ULANA_TOOLS     = 'X:\path\to\Qt\Tools' }   # CMake_64\bin and Ninja, if not on PATH
# if (-not $env:ULANA_MINGW)   { $env:ULANA_MINGW     = 'X:\path\to\llvm-mingw\bin' }
