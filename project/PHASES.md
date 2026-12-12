# Phase Log

## Phase 1

- **Time:** 13:31:18
- **Day:** 1
- **Date:** 2026-12-11
- **Phase name:** Phase 1 – Scope & resolved decisions; Dependencies & project structure (Day 1 setup)
- **What was done:**
  - Confirmed scope: only the weather CLI (the other 4 ideas were dropped).
  - Resolved decisions: TUI replaces the text mode entirely (no `--tui` flag); API key via `WEATHER_API_KEY`; Windows (x86_64); manual `gcc`/`cc` commands (make and cmake not installed); OpenTUI via `@opentui/core-win32-x64`; libcurl via the curl.se win64-mingw zip; TUI input: type a city + Enter fetches, `r` refreshes, `q` quits.
  - Installed libcurl (from `https://curl.se/windows/dl-8.24.0_1/curl-8.24.0_1-win64-mingw.zip`) into `weather-cli/deps/libcurl/` (include, `libcurl.dll.a`, `libcurl-x64.dll`).
  - Downloaded cJSON (`cJSON.h`, `cJSON.c`) into `weather-cli/deps/cjson/`.
  - Installed `@opentui/core-win32-x64` via npm (provides `opentui.h`, `opentui.lib`, `opentui.dll`).
  - Created project skeleton: `weather-cli/` with `main.c`, `weather.h`, `weather.c`, `http.h`, `http.c`, `json.h`, `json.c`, `utils.h`, `utils.c`, `tui.h`, `tui.c` (stubs with TODOs).
  - `main.c` reads `WEATHER_API_KEY` from env and requires a city argument; `fetch_weather` signature updated to `(const char *city, const char *api_key)`.
  - All `.c` files pass `gcc -fsyntax-only`.
- **Errors faced:**
  - `curl/curl.h` and `cJSON.h` were not installed initially (fatal error: No such file or directory).
  - PowerShell wildcard `*.c` in `foreach` did not expand (switched to `Get-ChildItem *.c`).
  - PowerShell quoting broke listing zip contents (switched to `Expand-Archive`).
  - `NULL` undeclared in `http.c` and `weather.c` (fixed by adding `#include <stddef.h>`).
  - First npm package guess (`@opentui/core-windows-x64`) was wrong (404); correct name is `@opentui/core-win32-x64`.
- **What was used:** gcc (`E:\ucrt64\bin\gcc.exe`), curl.exe (`C:\WINDOWS\system32\curl.exe`), PowerShell, npm, webfetch/websearch, shell copy/download commands, and the write/edit tools.

## Phase 2

- **Time:** 13:43:00
- **Day:** 2
- **Date:** 2026-12-11
- **Phase name:** Phase 2 – HTTP client (`http_get`)
- **What was done:**
  - Implemented `http.c` with the libcurl easy API (`curl_easy_init`, `CURLOPT_URL`, `CURLOPT_WRITEFUNCTION`, `CURLOPT_WRITEDATA`, `curl_easy_perform`, `curl_easy_cleanup`).
  - Added a growable response buffer with a write callback that keeps the body NUL-terminated.
  - `http_get(const char *url)` returns a heap-allocated body (caller frees) or `NULL` on transport failure.
- **Errors faced:**
  - Initially missing `<stddef.h>` for `NULL`; include added.
  - No other blocking errors; `gcc -fsyntax-only` passed.
- **What was used:** gcc, libcurl headers and `libcurl.dll.a`, PowerShell, write/edit tools.

## Phase 3

- **Time:** 13:43:00
- **Day:** 3
- **Date:** 2026-12-11
- **Phase name:** Phase 3 – JSON parsing with cJSON
- **What was done:**
  - Implemented `json.c` (`json_parse` / `json_free`) as thin wrappers over `cJSON_Parse` / `cJSON_Delete`.
  - Implemented `parse_weather()` in `weather.c`: reads `main.temp`, `main.feels_like`, `main.humidity`, `weather[0].description`, and `wind.speed`.
  - Implemented `fetch_weather()` to chain URL building → `http_get` → `parse_weather`, with ownership cleanup.
- **Errors faced:**
  - cJSON stores numbers in `valuedouble`/`valueint` and strings in `valuestring`; field access was corrected accordingly.
  - No blocking errors; all files passed the syntax check.
- **What was used:** vendored cJSON (`cJSON.h`, `cJSON.c`), gcc, shell, write/edit tools.

## Phase 4

- **Time:** 13:43:00
- **Day:** 4
- **Date:** 2026-12-11
- **Phase name:** Phase 4 – Request URL building
- **What was done:**
  - Added `build_url()` in `weather.c`: allocates the URL, replaces spaces in the city with `+`, and builds `https://api.openweathermap.org/data/2.5/weather?q=<city>&units=metric&appid=<key>`.
  - Wired `fetch_weather()` to `build_url()` and freed the URL after the request.
- **Errors faced:**
  - None blocking. Only space encoding is performed; city names containing commas (e.g. `London,UK`) are passed through unchanged.
- **What was used:** gcc, libcurl, shell, write/edit tools.

## Phase 5

- **Time:** 13:43:00
- **Day:** 5
- **Date:** 2026-12-11
- **Phase name:** Phase 5 – Display formatting and OpenTUI scene
- **What was done:**
  - Implemented `format_weather_text()` in `utils.c`, producing city, temperature, feels-like, humidity, wind, and description.
  - Implemented the OpenTUI scene in `tui.c`: context (`object_capacity`, `render_cells_max`), session output options, 80×24 remote renderer, root/box/text nodes, paint options, frame paint/commit, and `ot_session_drain_stdout`.
  - Added `tui.h`.
- **Errors faced:**
  - The OpenTUI C API is low-level and experimental (`OT_CONTEXT_ABI_VERSION == 2`); the scene/frame calls had to be derived from `opentui.h`.
  - A stray `return result;` in a `void` function was removed.
- **What was used:** `@opentui/core-win32-x64` headers (`opentui.h`) and DLL, gcc, shell, write/edit tools.

## Phase 6

- **Time:** 13:43:00
- **Day:** 6
- **Date:** 2026-12-11
- **Phase name:** Phase 6 – TUI interaction loop (input handling)
- **What was done:**
  - Implemented the interactive loop in `tui.c`: after each rendered frame, the user can type a city and press Enter to fetch it, press `r` (or Enter on an empty line) to refresh the current city, or press `q` to quit.
  - Re-fetches and re-renders on each successful request; `tui_run()` returns an exit status and `main.c` was wired to it.
- **Errors faced:**
  - OpenTUI's native input API (`ot_session_input_expect` / `ot_session_input_feed`) only parses raw terminal bytes and requires raw-console/event-loop plumbing; a stdin-based interactive loop was used instead (`opentui.h` input records: `kind`, `action`, `code`, payload spans).
  - A smoke test with a fake API key revealed that an error JSON body was accepted as a zeroed weather record; validation for `cod == 200` and `main.temp` was added.
- **What was used:** `opentui.h` input documentation, gcc, PowerShell smoke tests, shell, write/edit tools.

## Phase 7

- **Time:** 13:43:00
- **Day:** 7
- **Date:** 2026-12-11
- **Phase name:** Phase 7 – Full build, verification, README, cleanup
- **What was done:**
  - Linked the full executable with `gcc` and `-l:opentui.lib`; copied `libcurl-x64.dll` and `opentui.dll` next to `weather-cli.exe`.
  - Smoke-tested usage error, missing `WEATHER_API_KEY`, and a fake key (clean failure path).
  - Verified parsing/formatting with a realistic OpenWeatherMap payload via a temporary test harness: `PASS`.
  - Fixed three defects found during verification: `weather[0]` was read from the wrong cJSON child (description empty), wind speed was shown in m/s instead of km/h (now ×3.6), and API error responses are rejected.
  - Polished the interaction: the screen is cleared before each frame so prompts do not accumulate, the prompt shows the current city, and the usage message matches the executable name.
  - Wrote `weather-cli/README.md` (build/run instructions, key bindings, project layout, troubleshooting), added `weather-cli/.gitignore` for build artifacts, and removed temporary test files.
- **Errors faced:**
  - `-lopentui` did not resolve the MSVC-style `opentui.lib`; fixed by using the exact-file form `-l:opentui.lib`.
  - Description rendered empty because `weather_arr->child->child` pointed at the `id` member; corrected to `weather_arr->child`.
  - Wind was rendered as m/s while labeled km/h; converted at parse time.
  - PowerShell reports native stderr output as `NativeCommandError` inside pipelines (cosmetic, does not affect the program).
- **What was used:** gcc, PowerShell, `@opentui/core-win32-x64`, libcurl, cJSON, a temporary C test harness in the OpenCode temp directory, write/edit tools.

## Phase 8

- **Time:** 16:22:52
- **Day:** 8
- **Date:** 2026-12-12
- **Phase name:** Phase 8 – Single-command runner and repository documentation
- **What was done:**
  - Added root `run.ps1`: locates `gcc`, restores the OpenTUI npm package when missing, validates vendored dependencies, rebuilds only when sources are newer, stages both runtime DLLs, loads the API key, and launches the TUI.
  - Added `run.cmd` as the one-command entry point for both PowerShell and Command Prompt; it invokes `run.ps1` with `-ExecutionPolicy Bypass`.
  - Added runner switches: `-Rebuild`, `-Clean`, `-BuildOnly`, and `-Help`.
  - Added `.env` support: `WEATHER_API_KEY` is read from the environment first, then `project\weather-cli\.env`, then the repository-root `.env`.
  - Added `project/weather-cli/.env.example`, updated `.gitignore` files to exclude `.env`, and replaced the nested README with a short pointer to the root documentation.
  - Rewrote the root `README.md` as the canonical project document: quick start, runner behavior, features, usage, configuration, architecture, structure, manual build, and troubleshooting.
- **Errors faced:**
  - The runner parsed `WEATHER_API_KEY` from `.env` but did not export it to the child process, so the app still reported a missing key; fixed by assigning `$env:WEATHER_API_KEY` before launch.
  - The default PowerShell execution policy blocks `.ps1` scripts; `run.cmd` handles this with `-ExecutionPolicy Bypass`.
  - The README initially suggested calling `.\run.ps1` directly without mentioning the execution policy; corrected to recommend `run.cmd` and document the bypass form.
- **What was used:** PowerShell 5.1, `cmd.exe`, gcc, shell smoke tests, write/edit tools.

## Phase 9

- **Time:** 16:26:23
- **Day:** 9
- **Date:** 2026-12-12
- **Phase name:** Phase 9 – Folder-local runner shortcut
- **What was done:**
  - Added `project\run.cmd`, a small wrapper that forwards arguments to the root `run.ps1`.
  - The single command `.\run.cmd "London"` now also works when the terminal is inside `project\`, not only at the repository root.
  - Updated the root README and the nested README to document both locations.
- **Errors faced:**
  - `run.cmd` was not recognized when the terminal was in `project\` because the runner lived at the repository root; fixed with the folder-local wrapper.
  - Verified both plain `run.cmd` in `cmd.exe` and `.\run.cmd` in PowerShell.
- **What was used:** `cmd.exe`, PowerShell 5.1, write/edit tools.
