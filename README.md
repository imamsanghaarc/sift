# Weather CLI

**A polished terminal weather client for Windows, written in C11.**

![Language](https://img.shields.io/badge/language-C11-blue)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)
![UI](https://img.shields.io/badge/UI-OpenTUI-6f42c1)

Weather CLI fetches live conditions from [OpenWeatherMap](https://openweathermap.org/)
and renders them in a stunning three-panel terminal UI using [OpenTUI](https://opentui.com/):
a cyan header, a white weather data card, and a green input panel.
A single runner command handles the toolchain check, compilation, runtime DLLs,
API-key loading, and launch.

A fallback API key is built in locally so you can run immediately without
setting anything up (see Configuration below).

---

## Quick start

### 1. Clone the repository

```powershell
git clone https://github.com/imamsanghaarc/sift.git
cd sift
```

### 2. Add your OpenWeatherMap API key

```powershell
Copy-Item project\weather-cli\.env.example project\weather-cli\.env
notepad project\weather-cli\.env
```

Set the value in `.env`:

```dotenv
WEATHER_API_KEY=your-openweathermap-api-key
```

Get a free key at <https://home.openweathermap.org/api_keys>. You can also set
`WEATHER_API_KEY` in your environment instead.

### 3. Run

```powershell
.\run.cmd "London"
```

Or run with no city to open with a blank prompt, then type a city at the
`City: --   |   r = refresh   q = quit:` prompt:

```powershell
.\run.cmd
```

The first run compiles the project automatically. Later runs reuse the existing
binary unless a source file has changed.

Already inside the `project\` folder? The same command works there too — that
folder contains a small wrapper that invokes the runner at the repository root.
From the repository root you can also use `cd project` first if you prefer.

> `run.cmd` is the recommended entry point because it works in both PowerShell
> and Command Prompt and bypasses PowerShell execution-policy restrictions. The
> underlying runner is `run.ps1`; if your execution policy allows scripts, use
> `.\run.ps1 "London"`, or run
> `powershell -ExecutionPolicy Bypass -File .\run.ps1 "London"`.

---

## What the runner does

| Step | Action |
|---|---|
| **Toolchain** | Finds `gcc` on `PATH` (or the UCRT64 default) |
| **Dependencies** | Restores `@opentui/core-win32-x64` with npm if it is missing |
| **Build** | Recompiles `weather-cli.exe` when sources are newer or `-Rebuild` is used |
| **Runtime** | Copies `libcurl-x64.dll` and `opentui.dll` next to the executable |
| **Configuration** | Loads `WEATHER_API_KEY` from the environment or `.env` |
| **Launch** | Starts the TUI with the requested city |

## Features

- Live current weather: temperature, feels-like temperature, humidity, wind speed,
  and condition description.
- **Stunning three-panel OpenTUI UI**: cyan header, white weather data card,
  green input panel — all with colored borders on a dark background.
- Change city without restarting the program.
- Metric units: °C and km/h.
- API key kept out of source control; `.env` is ignored by git.
- Built-in fallback API key (local only, not committed) so you can run immediately.
- Self-contained Windows build with vendored libcurl and cJSON.

## Usage

Pass the initial city as the first argument:

```powershell
.\run.cmd "London"
```

After the weather card is drawn, the prompt shows the current city:

```text
City [London] (type name + Enter, 'r' refresh, 'q' quit):
```

| Input | Action |
|---|---|
| Type a city name + **Enter** | Fetch and display that city |
| **Enter** on an empty line, or `r` | Refresh the current city |
| `q` | Quit |

### Runner options

| Option | Effect |
|---|---|
| `-Rebuild` | Force a rebuild before running |
| `-Clean` | Remove the executable and staged DLLs, then rebuild and run |
| `-BuildOnly` | Build and stage runtime files without launching the app |
| `-Help` | Show command help |

Examples:

```powershell
.\run.cmd "Tokyo"
.\run.cmd -Rebuild "Paris"
.\run.cmd -Clean "New York"
.\run.cmd -BuildOnly
.\run.cmd -Help
```

### Example output

```
┌──────────────────────────────────────────────────────────────────────────────┐
│=== WEATHER CLI ===                                                           │
│Live weather for any city                                                     │
└──────────────────────────────────────────────────────────────────────────────┘
┌──────────────────────────────────────────────────────────────────────────────┐
│City:      London                                                             │
│Temp:      5.6 C                                                              │
│Feels like: 3.6 C                                                             │
│Humidity:  86%                                                                │
│Wind:      9.3 km/h                                                           │
│Condition: broken clouds                                                      │
└──────────────────────────────────────────────────────────────────────────────┘
┌──────────────────────────────────────────────────────────────────────────────┐
│Type a city and press Enter   |   r = refresh   q = quit                      │
│City: London   |   r = refresh   q = quit                                     │
└──────────────────────────────────────────────────────────────────────────────┘
```

The header uses a cyan border, the weather card uses white, and the input panel
uses green — all rendered on a dark background by OpenTUI.

## Configuration

The API key is resolved in this order:

1. The `WEATHER_API_KEY` environment variable.
2. `project\weather-cli\.env`.
3. `.env` in the repository root.

Set it for the current PowerShell session:

```powershell
$env:WEATHER_API_KEY = "your-key"
```

Or persist it for your user account:

```powershell
[Environment]::SetEnvironmentVariable("WEATHER_API_KEY", "your-key", "User")
```

`.env` files are listed in `.gitignore` and are never committed.

A built-in fallback key (local only, not committed) lets you run immediately
without setting anything up — just run `.\run.cmd` and it works.

## How it works

1. `main.c` reads the city argument and the API key.
2. `weather.c` builds the request URL, calls `http_get`, and parses the response
   with cJSON into a `WeatherData` structure.
3. `utils.c` formats the fields for display.
4. `tui.c` updates an OpenTUI text node, commits the frame, and drains it to
   stdout.
5. The interaction loop fetches the next city or refreshes the current one.

Request URL:

```text
https://api.openweathermap.org/data/2.5/weather?q=<city>&units=metric&appid=<key>
```

## Project structure

```text
sift/
├── run.cmd                     One-command entry point (CMD/PowerShell)
├── run.ps1                     Build, dependency, and launch logic
├── README.md                   This file
└── project/
    ├── run.cmd                 Runner shortcut for this folder
    ├── PLAN.md                 Original project plan and decisions
    ├── PHASES.md               Day-by-day implementation log
    └── weather-cli/
        ├── main.c              Entry point and configuration
        ├── weather.h / .c      WeatherData, URL building, fetch, parse
        ├── http.h / .c         libcurl HTTP client
        ├── json.h / .c         cJSON wrappers
        ├── utils.h / .c        Display formatting
        ├── tui.h / .c          OpenTUI scene and interaction loop
        ├── .env.example        API key template
        ├── deps/
        │   ├── libcurl/        Headers, import library, runtime DLL
        │   └── cjson/          cJSON source
        └── node_modules/
            └── @opentui/core-win32-x64/   OpenTUI headers and binaries
```

## Manual build

If you prefer to build without the runner:

```powershell
cd project\weather-cli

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

`-l:opentui.lib` is required because MinGW's normal `-lopentui` lookup does not
find the MSVC-style `opentui.lib` import library.

## Troubleshooting

| Symptom | Fix |
|---|---|
| `run.cmd` is not recognized | Run it from the repository root as `.\run.cmd "London"` |
| PowerShell blocks `.ps1` files | Use `run.cmd`; it bypasses the execution policy for this invocation |
| `gcc was not found` | Install UCRT64 MinGW and add `gcc` to `PATH` |
| `WEATHER_API_KEY is not set` | Create `project\weather-cli\.env` from `.env.example`, or set the environment variable |
| `failed to fetch weather for <city>` | Check the key, city spelling, and internet connection; new keys can take a few minutes to activate |
| `libcurl-x64.dll was not found` | Run `.\run.cmd -Rebuild`, or copy the DLL from `deps\libcurl\` next to the executable |
| `opentui.dll was not found` | Run `.\run.cmd -Rebuild`, or copy it from `node_modules\@opentui\core-win32-x64\` |
| Garbled box or `°` characters | Use Windows Terminal or another UTF-8 capable terminal |
| OpenTUI restore fails | Install Node.js/npm, then run `.\run.cmd -Rebuild` |

## Development

- Language: C11, no external build system required.
- Dependencies are vendored so the repository builds without network access
  (except for the optional npm restore).
- The OpenTUI C API is experimental; the project targets
  `OT_CONTEXT_ABI_VERSION == 2`.
- See [`project/PLAN.md`](project/PLAN.md) for design decisions and
  [`project/PHASES.md`](project/PHASES.md) for the implementation log.

## License

No license file is included. Contact the repository owner for permission to
reuse or redistribute this code.
