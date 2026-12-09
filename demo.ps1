$ErrorActionPreference = "Stop"

Write-Host "== sift demo ==" -ForegroundColor Cyan
Write-Host ""

Write-Host "1) Show parsed AST" -ForegroundColor Yellow
.\sift.exe --ast "(ab|c)*d"
Write-Host ""

Write-Host "2) One command using *, +, ., class, and |" -ForegroundColor Yellow
"a9z catz foo" | .\sift.exe -o "(cat|a[0-9].)*z+"
Write-Host ""

Write-Host "3) Case-insensitive search (-i)" -ForegroundColor Yellow
.\sift.exe -n -i "foo" tests\fixtures\sample.txt
Write-Host ""

Write-Host "4) Only-matching output (-o)" -ForegroundColor Yellow
.\sift.exe -o "[A-Za-z_][A-Za-z0-9_]*" src\sift.c | Select-Object -First 10
Write-Host ""

Write-Host "5) Invert match (-v)" -ForegroundColor Yellow
.\sift.exe -v "foo|bar" tests\fixtures\sample.txt
Write-Host ""

Write-Host "Demo complete." -ForegroundColor Green
