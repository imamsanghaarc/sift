#requires -Version 5.1
<#
.SYNOPSIS
    Builds (when needed) and runs the Weather CLI.

.DESCRIPTION
    One entry point for the project:
      * locates gcc
      * restores the OpenTUI npm package if it is missing
      * rebuilds weather-cli.exe when sources are newer
      * stages libcurl-x64.dll and opentui.dll next to the executable
      * loads WEATHER_API_KEY from the environment or a .env file
      * launches the TUI

.EXAMPLE
    .\run.ps1 "London"

.EXAMPLE
    .\run.ps1 -BuildOnly

.EXAMPLE
    .\run.ps1 -Clean "New York"
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [string]$City,

    [switch]$Rebuild,
    [switch]$Clean,
    [switch]$BuildOnly,
    [switch]$Help
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot    = $PSScriptRoot
$projectRoot = Join-Path $repoRoot 'project\weather-cli'
$exePath     = Join-Path $projectRoot 'weather-cli.exe'

function Write-Step {
    param([string]$Message)
    Write-Host "==> $Message" -ForegroundColor Cyan
}

function Write-Detail {
    param([string]$Message)
    Write-Host "    $Message" -ForegroundColor DarkGray
}

function Stop-Runner {
    param(
        [string]$Message,
        [int]$Code = 1
    )
    Write-Host "error: $Message" -ForegroundColor Red
    exit $Code
}

function Show-Usage {
    @"
Weather CLI runner

Usage:
  .\run.cmd "London" [options]
  .\run.ps1 "London" [options]

Options:
  -Rebuild      Force a rebuild before running
  -Clean        Remove build outputs, then rebuild and run
  -BuildOnly    Build and stage runtime files without launching the app
  -Help         Show this help

Configuration:
  WEATHER_API_KEY can be set in the environment or in
  project\weather-cli\.env (see .env.example).

Examples:
  .\run.cmd "London"
  .\run.cmd -BuildOnly
  .\run.cmd -Clean "New York"
"@ | Write-Host
}

if ($Help) {
    Show-Usage
    exit 0
}

if (-not (Test-Path -LiteralPath $projectRoot)) {
    Stop-Runner "Project folder not found: $projectRoot"
}

# ---------------------------------------------------------------------------
# Toolchain
# ---------------------------------------------------------------------------
$gcc = $null
$gccCommand = Get-Command gcc -ErrorAction SilentlyContinue
if ($gccCommand) {
    $gcc = $gccCommand.Source
} elseif (Test-Path -LiteralPath 'E:\ucrt64\bin\gcc.exe') {
    $gcc = 'E:\ucrt64\bin\gcc.exe'
} else {
    Stop-Runner "gcc was not found. Install UCRT64 MinGW and add it to PATH."
}
Write-Detail "Using gcc: $gcc"

# ---------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------
$opentuiDir    = Join-Path $projectRoot 'node_modules\@opentui\core-win32-x64'
$opentuiHeader = Join-Path $opentuiDir 'opentui.h'
$opentuiLib    = Join-Path $opentuiDir 'opentui.lib'
$opentuiDll    = Join-Path $opentuiDir 'opentui.dll'

$curlHeader  = Join-Path $projectRoot 'deps\libcurl\include\curl\curl.h'
$curlLib     = Join-Path $projectRoot 'deps\libcurl\libcurl.dll.a'
$curlDll     = Join-Path $projectRoot 'deps\libcurl\libcurl-x64.dll'
$cjsonSource = Join-Path $projectRoot 'deps\cjson\cJSON.c'
$cjsonHeader = Join-Path $projectRoot 'deps\cjson\cJSON.h'

if (-not (Test-Path -LiteralPath $opentuiHeader)) {
    Write-Step 'Restoring the OpenTUI package'
    $npm = Get-Command npm -ErrorAction SilentlyContinue
    if (-not $npm) {
        Stop-Runner 'OpenTUI is missing and npm is not available. Install Node.js, then run: npm install --prefix "project\weather-cli"'
    }

    Push-Location -LiteralPath $projectRoot
    try {
        & npm install --no-audit --no-fund
        $npmExit = $LASTEXITCODE
    } finally {
        Pop-Location
    }
    if ($npmExit -ne 0) {
        Stop-Runner "npm install failed with exit code $npmExit."
    }
}

$requiredFiles = @(
    $curlHeader, $curlLib, $curlDll,
    $cjsonSource, $cjsonHeader,
    $opentuiHeader, $opentuiLib, $opentuiDll
)
foreach ($file in $requiredFiles) {
    if (-not (Test-Path -LiteralPath $file)) {
        Stop-Runner "Missing dependency: $file"
    }
}

# ---------------------------------------------------------------------------
# Build when stale (or when asked)
# ---------------------------------------------------------------------------
if ($Clean) {
    Write-Step 'Removing build outputs'
    $cleanPaths = @(
        $exePath,
        (Join-Path $projectRoot 'libcurl-x64.dll'),
        (Join-Path $projectRoot 'opentui.dll')
    )
    foreach ($path in $cleanPaths) {
        if (Test-Path -LiteralPath $path) {
            Remove-Item -LiteralPath $path -Force
        }
    }
}

$sourceFiles = @(
    'main.c', 'weather.c', 'http.c', 'json.c', 'utils.c', 'tui.c',
    'weather.h', 'http.h', 'json.h', 'utils.h', 'tui.h',
    'deps\cjson\cJSON.c', 'deps\cjson\cJSON.h', 'package.json'
) | ForEach-Object { Join-Path $projectRoot $_ }

$needsBuild = $true
if (-not $Rebuild -and (Test-Path -LiteralPath $exePath)) {
    $exeTime = (Get-Item -LiteralPath $exePath).LastWriteTimeUtc
    $needsBuild = $false
    foreach ($source in $sourceFiles) {
        if ((Test-Path -LiteralPath $source) -and
            (Get-Item -LiteralPath $source).LastWriteTimeUtc -gt $exeTime) {
            $needsBuild = $true
            break
        }
    }
}

if ($needsBuild) {
    Write-Step 'Building weather-cli.exe'
    $gccArgs = @(
        '-std=c11', '-O2', '-Wall', '-Wextra',
        '-Ideps\libcurl\include', '-Ideps\cjson', '-Inode_modules\@opentui\core-win32-x64',
        'main.c', 'weather.c', 'http.c', 'json.c', 'utils.c', 'tui.c',
        'deps\cjson\cJSON.c',
        '-Ldeps\libcurl', '-lcurl',
        '-Lnode_modules\@opentui\core-win32-x64', '-l:opentui.lib',
        '-o', 'weather-cli.exe'
    )

    Push-Location -LiteralPath $projectRoot
    try {
        & $gcc @gccArgs
        $buildExit = $LASTEXITCODE
    } finally {
        Pop-Location
    }
    if ($buildExit -ne 0) {
        Stop-Runner "Build failed with exit code $buildExit."
    }
    Write-Detail 'Build succeeded.'
} else {
    Write-Detail 'weather-cli.exe is up to date.'
}

# ---------------------------------------------------------------------------
# Stage runtime DLLs next to the executable
# ---------------------------------------------------------------------------
function Copy-RuntimeFile {
    param(
        [string]$Source,
        [string]$Destination
    )

    if (-not (Test-Path -LiteralPath $Destination) -or
        (Get-Item -LiteralPath $Source).LastWriteTimeUtc -gt
        (Get-Item -LiteralPath $Destination).LastWriteTimeUtc) {
        Copy-Item -LiteralPath $Source -Destination $Destination -Force
        Write-Detail "Staged $(Split-Path -Leaf $Destination)"
    }
}

Write-Step 'Staging runtime DLLs'
Copy-RuntimeFile -Source $curlDll -Destination (Join-Path $projectRoot 'libcurl-x64.dll')
Copy-RuntimeFile -Source $opentuiDll -Destination (Join-Path $projectRoot 'opentui.dll')

if ($BuildOnly) {
    Write-Step 'Build complete'
    exit 0
}

# ---------------------------------------------------------------------------
# City + API key
# ---------------------------------------------------------------------------
# City is optional. When omitted, the TUI opens with a blank prompt so the
# user can type a city and press Enter to fetch it.

function Read-DotEnvValue {
    param(
        [string]$Path,
        [string]$Name
    )

    foreach ($line in Get-Content -LiteralPath $Path) {
        $trimmed = $line.Trim()
        if ($trimmed.Length -eq 0 -or $trimmed.StartsWith('#')) { continue }

        $separator = $trimmed.IndexOf('=')
        if ($separator -lt 1) { continue }

        $key = $trimmed.Substring(0, $separator).Trim()
        if ($key -eq $Name) {
            return $trimmed.Substring($separator + 1).Trim().Trim('"').Trim("'")
        }
    }
    return $null
}

$apiKey = $env:WEATHER_API_KEY
$envCandidates = @(
    (Join-Path $projectRoot '.env'),
    (Join-Path $repoRoot '.env')
)

foreach ($envFile in $envCandidates) {
    if (-not [string]::IsNullOrWhiteSpace($apiKey)) { break }
    if (Test-Path -LiteralPath $envFile) {
        $apiKey = Read-DotEnvValue -Path $envFile -Name 'WEATHER_API_KEY'
        if (-not [string]::IsNullOrWhiteSpace($apiKey)) {
            Write-Detail "Loaded WEATHER_API_KEY from $envFile"
        }
    }
}

if ([string]::IsNullOrWhiteSpace($apiKey)) {
    Stop-Runner @"
WEATHER_API_KEY is not set.

Set it for this PowerShell session:
  `$env:WEATHER_API_KEY = "your-key"

Or copy project\weather-cli\.env.example to project\weather-cli\.env
and put your key in it.

Get a free key at https://home.openweathermap.org/api_keys
"@
}

# ---------------------------------------------------------------------------
# Run
# ---------------------------------------------------------------------------
# The app reads its key from its own environment, so export whatever was
# found in the environment or in .env before launching it.
$env:WEATHER_API_KEY = $apiKey

Write-Step "Starting Weather CLI for '$City'"
Push-Location -LiteralPath $projectRoot
try {
    & $exePath $City
    $appExit = $LASTEXITCODE
} finally {
    Pop-Location
}

exit $appExit
