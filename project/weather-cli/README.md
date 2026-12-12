# weather-cli

Implementation of the Weather CLI. Full documentation — quick start, controls,
configuration, architecture, and troubleshooting — lives in the
[repository README](../../README.md).

## Run from this folder or the repository root

```powershell
.\run.cmd "London"
```

The runner builds the executable when needed, stages the runtime DLLs, and loads
`WEATHER_API_KEY` from the environment or `.env`.

## Local configuration

```powershell
Copy-Item .env.example .env
notepad .env
```

## Manual build

```powershell
gcc -std=c11 -O2 -Wall -Wextra `
    -Ideps\libcurl\include -Ideps\cjson -Inode_modules\@opentui\core-win32-x64 `
    main.c weather.c http.c json.c utils.c tui.c deps\cjson\cJSON.c `
    -Ldeps\libcurl -lcurl `
    -Lnode_modules\@opentui\core-win32-x64 -l:opentui.lib `
    -o weather-cli.exe

Copy-Item deps\libcurl\libcurl-x64.dll . -Force
Copy-Item node_modules\@opentui\core-win32-x64\opentui.dll . -Force
.\weather-cli.exe "London"
```
