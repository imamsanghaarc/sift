$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

& (Join-Path $root "build.bat")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $args -or $args.Count -eq 0) {
  $uiDir = Join-Path $root "ui"
  $nodeModules = Join-Path $uiDir "node_modules"
  if (-not (Test-Path $nodeModules)) {
    Write-Host "Installing UI dependencies (@opentui/core)..."
    Push-Location $uiDir
    try {
      & npm install --no-audit --no-fund
      if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    } finally {
      Pop-Location
    }
  }

  $uiScript = Join-Path $uiDir "sift-ui.mjs"
  $bun = Get-Command bun -ErrorAction SilentlyContinue
  if ($bun) {
    & $bun.Source $uiScript
    exit $LASTEXITCODE
  }

  # OpenTUI native runtime currently works via Bun in this environment.
  & npx -y bun $uiScript
  exit $LASTEXITCODE
}

& (Join-Path $root "sift.exe") @args
exit $LASTEXITCODE
