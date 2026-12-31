# AGENTS.md — Weather CLI

Compact guide for agents working in this repo. Every line answers: "Would an agent likely miss this without help?"

## Repo
Native Windows GUI weather client in C11. Single AccuWeather panel. Built with manual `gcc` (no make/cmake). Entry point: `project\weather-cli\main.c` → `gui_run()` in `gui.c`.

## Build / run
- **Build from**: `project\weather-cli\`
- **Runner** (recommended): `.\run.cmd "CityName"` from repo root or `project\`
- **PowerShell**: `.\run.ps1 "CityName"`
- **Manual gcc** (exact command, run from `project\weather-cli\`):

```
gcc -std=c11 -O2 -Wall -Wextra -DWINVER=0x0600 -D_WIN32_WINNT=0x0600 ^
    -Ideps\libcurl\include -Ideps\cjson ^
    main.c weather.c http.c json.c utils.c gui.c accuweather.c deps\cjson\cJSON.c ^
    -Ldeps\libcurl -lcurl -luser32 -lgdi32 -lcomctl32 -lkernel32 -lws2_32 ^
    -o weather-cli.exe
```

- Then copy `deps\libcurl\libcurl-x64.dll` next to `weather-cli.exe` (runner does this automatically).
- `run.ps1` only rebuilds when sources are newer than `weather-cli.exe` (use `-Rebuild` to force, `-Clean` to remove outputs first).
- `run.ps1` finds gcc on PATH or at `E:\ucrt64\bin\gcc.exe`.

## API keys
- `WEATHER_API_KEY` and `ACCUWEATHER_API_KEY` read from env, then `.env` (repo root or `project\weather-cli\`), then built-in fallbacks in `main.c`.
- `.env` is gitignored — never commit it.
- `run.ps1` exports found keys into the child process env before launching the exe.

## Tests
- `project\weather-cli\test_weather.c` — 11 unit tests for JSON parsing (OpenWeatherMap only).
- Compile separately: `gcc test_weather.c weather.c json.c utils.c deps\cjson\cJSON.c -Ideps\cjson -o test_weather.exe` then run it.

## Source layout (weather-cli/)
- `main.c` — `WinMain`, reads cmd-line city + API keys, calls `gui_run()`
- `gui.c` / `gui.h` — Win32 GUI window, single AccuWeather panel, input loop
- `weather.c` / `weather.h` — `WeatherData` struct, URL building, fetch/parse for both providers
- `accuweather.c` / `accuweather.h` — two-step AccuWeather API (search city → conditions)
- `http.c` / `http.h` — libcurl `http_get()`
- `json.c` / `json.h` — cJSON `json_parse()` / `json_free()` wrappers
- `utils.c` / `utils.h` — `format_weather_text()`
- `deps\libcurl\` — headers + `libcurl.dll.a` + `libcurl-x64.dll`
- `deps\cjson\` — `cJSON.h`, `cJSON.c`

## Gotchas
- The build must run from `project\weather-cli\` (relative include/lib paths). `run.ps1` does `Push-Location` there.
- `libcurl-x64.dll` must sit next to `weather-cli.exe` at runtime or the app won't start.
- `.env` is ignored by git; don't add it to version control.
- No OpenTUI, no npm, no external UI frameworks — pure Win32 API.
- GUI source is `gui.c`/`gui.h` (deleted and recreated during the overlap fix — confirm they exist before building).

## Key files to read first
- `run.ps1` — build/run logic and dependency validation
- `main.c` — entry point, fallback keys
- `weather.h` — `WeatherData` struct (all available fields)
- `accuweather.c` — AccuWeather JSON field mappings