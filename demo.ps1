$ErrorActionPreference = "Stop"

$Sift = Join-Path $PSScriptRoot "sift.exe"
if (-not (Test-Path $Sift)) {
  throw "sift.exe not found. Run .\build.bat first."
}

Write-Host "== sift demo ==" -ForegroundColor Cyan
Write-Host ""

Write-Host "1) Show parsed AST" -ForegroundColor Yellow
& $Sift --ast "(ab|c)*d"
Write-Host ""

Write-Host "2) One command using *, +, ., class, and |" -ForegroundColor Yellow
"a9z catz foo" | & $Sift -o "(cat|a[0-9].)*z+"
Write-Host ""

Write-Host "3) Case-insensitive search (-i)" -ForegroundColor Yellow
& $Sift -n -i "foo" (Join-Path $PSScriptRoot "tests\fixtures\sample.txt")
Write-Host ""

Write-Host "4) Only-matching output (-o)" -ForegroundColor Yellow
& $Sift -o "[A-Za-z_][A-Za-z0-9_]*" (Join-Path $PSScriptRoot "src\sift.c") | Select-Object -First 10
Write-Host ""

Write-Host "5) Invert match (-v)" -ForegroundColor Yellow
& $Sift -v "foo|bar" (Join-Path $PSScriptRoot "tests\fixtures\sample.txt")
Write-Host ""

Write-Host "Demo complete." -ForegroundColor Green
