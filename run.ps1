$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

& (Join-Path $root "build.bat")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $args -or $args.Count -eq 0) {
  & (Join-Path $root "demo.ps1")
  exit $LASTEXITCODE
}

& (Join-Path $root "sift.exe") @args
exit $LASTEXITCODE
