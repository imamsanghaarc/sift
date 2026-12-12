# Weather CLI Project Plan

## Phase 1: Scope & resolved decisions

**Scope:** Only the **Command-line Weather CLI** (previously "Idea 1"). The other 4 ideas are dropped.

The project has **one frontend only**: a **TUI built with OpenTUI** (C API). The text mode is removed — the TUI replaces it entirely (no `--tui` flag; the program always renders via OpenTUI).

**Resolved decisions:**

| Question | Decision |
|---|---|
| Scope | Only the weather CLI |
| TUI mode | Replaces the text mode entirely (no `--tui` flag; always render via OpenTUI) |
| API key | Environment variable `WEATHER_API_KEY` |
| Platform | Windows (x86_64) |
| Build system | Manual `gcc`/`cc` commands (gcc is available; make and cmake are not installed). A Makefile can be added later if desired. |
| OpenTUI | `@opentui/core-win32-x64` npm package (prebuilt win32-x64 binaries) |
| libcurl install | curl.se win64-mingw zip; link via import library (`libcurl.dll.a`) and ship the runtime DLL `libcurl-x64.dll` next to the executable |
| TUI input | City is changeable: type a city and press Enter to fetch; `r` refreshes the current city; `q` quits |

---

## Phase 2: Dependencies & project structure

**Dependencies to install:**

- **libcurl** — download the official curl-for-win x64-mingw zip: `https://curl.se/windows/dl-8.24.0_1/curl-8.24.0_1-win64-mingw.zip` (or the "latest" fixed URL: `https://curl.se/windows/latest.cgi?p=win64-mingw.zip`), extract, and use:
  - import lib: `<extract>\curl-8.24.0_1-win64-mingw\lib\libcurl.dll.a`
  - runtime DLL: `<extract>\curl-8.24.0_1-win64-mingw\bin\libcurl-x64.dll` (copy next to the built executable)
- **cJSON** — single header `cJSON.h` + `cJSON.c`; vendor from https://github.com/DaveGamble/cJSON.
- **OpenTUI** (Windows prebuilt) — `npm install @opentui/core-win32-x64`. Provides `opentui.h`, `opentui.dll`, and `opentui.lib` in `node_modules/@opentui/core-win32-x64`.

**Project structure (weather-cli/):**

```
weather-cli/
├── main.c          – arg parsing (city), env var API key, dispatch (always TUI mode)
├── weather.h/c     – WeatherData, fetch_weather, parse_weather (no print_weather)
├── http.h/c        – http_get() via libcurl
├── json.h/c        – cJSON wrappers
├── utils.h/c       – string helpers, format_weather_text() (builds the display string for the TUI)
└── tui.h/c         – OpenTUI integration (context/session/scene, render, input)
```

---

## Phase 3: Design

### 3.1 Data flow

1. Read API key from `WEATHER_API_KEY`.
2. Parse args: `weather "City"` (only the city argument; no `--tui` flag).
3. Build URL: `https://api.openweathermap.org/data/2.5/weather?q=<city>&units=metric&appid=<key>`.
4. `http_get` (libcurl) → JSON string.
5. `parse_weather` (cJSON) → `WeatherData`.
6. Render via OpenTUI (the TUI shows everything a weather CLI should have).

### 3.2 TUI content

The TUI must display all weather fields:
- city name
- temperature
- feels-like temperature
- humidity
- wind speed
- condition description (e.g., "clear sky")

These are formatted into a single display string via `format_weather_text()` in `utils.c`, then set on a text node in the OpenTUI scene.

### 3.3 Input & key handling

- The TUI has a text input where the user can type a city name.
- Pressing **Enter** fetches weather for the typed city and updates the display.
- Pressing **r** re-fetches the current city.
- Pressing **q** quits.

### 3.4 OpenTUI integration (TUI mode)

Steps (from the OpenTUI C docs example):

1. Include `opentui.h`; link against `opentui.dll`/`opentui.lib` from the npm package dir.
2. Create `ot_context` (options: object_capacity, render_cells_max).
3. Create `ot_session` (output options: chunk_size, span_capacity, max_bytes).
4. Attach a renderer (e.g., 80x24) via `ot_session_attach_renderer`.
5. Create scene root node; create box + text nodes; set text to the formatted weather summary; set paint options on the box; move nodes into hierarchy.
6. `ot_scene_paint` → frame request; `ot_scene_frame_commit` → encode + queue output; deliver via `ot_session_drain_stdout` or an output writer callback.
7. Input handling is wired through the session's event callbacks (city input, Enter to fetch, `r` refresh, `q` quit).

### 3.5 Error handling

- Missing city argument → usage message, exit 1.
- Missing API key → error + hint.
- `http_get` returns NULL → "network error / invalid URL".
- `cJSON_Parse` fails → "invalid response".
- API returns `"cod": "404"` → friendly "City 'X' not found".
- Always `free` the JSON body and the struct.

---

## Phase 4: 7-day implementation plan (detailed)

- **Day 1:** Install dependencies (curl.se zip for libcurl, cJSON, `@opentui/core-win32-x64`); create project skeleton; `main.c` arg parsing; read API key from env `WEATHER_API_KEY`.
- **Day 2:** `http_get` via libcurl; test with a fixed URL.
- **Day 3:** cJSON parsing of the weather fields.
- **Day 4:** Build URL with city/key; unit conversion helper (if needed for display).
- **Day 5:** `format_weather_text()` in `utils.c`; create the TUI scene (box + text node) showing all weather fields.
- **Day 6:** Input handling (type city + Enter, `r` refresh, `q` quit) and re-render when new data arrives.
- **Day 7:** README, cleanup, remove debug prints.

**Status (2026-12-11):** Days 1–7 complete. The executable builds with the documented
`gcc` command, parsing/formatting was verified against a realistic OpenWeatherMap
payload, and build/run docs live in `weather-cli/README.md`. See `PHASES.md` for the
per-day log.

**Post-plan addition (2026-12-12):** Added a one-command build-and-run entry point
(`run.cmd` / `run.ps1`) with dependency checks, stale-build detection, runtime DLL
staging, and `.env` API-key support. The canonical documentation is now the root
`README.md`; the nested README points to it. A folder-local `project\run.cmd`
shortcut makes the same command work from the `project\` directory.

---

## Phase 5: Open items to confirm

Confirmed and implemented key bindings:

- **Enter** — fetch weather for the typed city (empty input refreshes the current city).
- **r** — refresh the current city.
- **q** — quit.

Everything is decided and implemented.
