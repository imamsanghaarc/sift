@echo off
setlocal
rem Fallback build script for when `make` is not installed.
rem Update the file list below as you add source files in later phases.
set CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude

gcc %CFLAGS% src\sift.c src\matcher.c src\ast.c src\parse.c src\search.c src\nfa.c -o sift.exe
if errorlevel 1 (
    echo Build failed.
    exit /b 1
)
echo Built sift.exe
