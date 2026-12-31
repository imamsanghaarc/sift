# Sift

**A native Windows GUI weather client for Windows, written in C11.**

![Language](https://img.shields.io/badge/language-C11-blue)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)
![UI](https://img.shields.io/badge/UI-Win32%20API-blue)
[![Architecture diagram](https://gitdiagram.com/diagram-badge.svg)](https://gitdiagram.com/imamsanghaarc/sift?utm_source=readme&utm_medium=badge)

Weather CLI fetches live conditions from [OpenWeatherMap](https://openweathermap.org/)
and renders them in a clean native Windows window using the **Win32 API** — no
external UI frameworks required. A single runner command handles the toolchain
check, compilation, runtime DLLs, API-key loading, and launch.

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

Or run with no city — the GUI opens with a blank city field where you can type
any city and click **Fetch**:

```powershell
.\run.cmd
```

The first run compiles the project automatically. Later runs reuse the existing
binary unless a source file has changed.

Already inside the `project\` folder? The same command works there too — that
folder contains a small wrapper that invokes the runner at the repository root.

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
| **Build** | Recompiles `weather-cli.exe` when sources are newer or `-Rebuild` is used |
| **Runtime** | Copies `libcurl-x64.dll` next to the executable |
| **Configuration** | Loads `WEATHER_API_KEY` from the environment or `.env` |
| **Launch** | Starts the native Windows GUI with the requested city |

## Features

- Live current weather: temperature, feels-like temperature, humidity, wind speed,
  and condition description.
- **Native Windows GUI** — built with Win32 API (no external UI dependencies).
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

Or run with no argument to open with a blank city field:

```powershell
.\run.cmd
```

In the GUI window:

| Control | Action |
|---|---|
| Type a city name + **Fetch** | Fetch and display that city's weather |
| **Enter** (in the city field) | Same as clicking Fetch |
| **Quit** button | Close the application |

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

## Configuration

The API key is resolved in this order:

1. The `WEATHER_API_KEY` environment variable.
2. `project\weather-cli\.env`.
3. `.env` in the repository root.
4. A built-in fallback key (local only, not committed).

Set it for the current PowerShell session:

```powershell
$env:WEATHER_API_KEY = "your-key"
```

Or persist it for your user account:

```powershell
[Environment]::SetEnvironmentVariable("WEATHER_API_KEY", "your-key", "User")
```

Or use a `.env` file:

```powershell
Copy-Item project\weather-cli\.env.example project\weather-cli\.env
notepad project\weather-cli\.env
```

`.env` files are listed in `.gitignore` and are never committed.

Get a free key at <https://home.openweathermap.org/api_keys>. New keys can take
up to 2 hours to activate.

A built-in fallback key (local only, not committed) lets you run immediately
without setting anything up — just run `.\run.cmd` and it works.

## How it works

1. `main.c` (`WinMain`) reads the city argument and the API key.
2. `gui.c` creates a native Windows window with Win32 controls (Edit, Button,
   Static) and runs the message loop.
3. `weather.c` builds the request URL, calls `http_get`, and parses the response
   with cJSON into a `WeatherData` structure.
4. `utils.c` formats the fields for display.
5. `http.c` (libcurl) fetches the JSON from OpenWeatherMap.
6. When the user clicks **Fetch** or presses Enter, `gui.c` fetches weather for
   the typed city and updates all labels.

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
        ├── main.c              Entry point (WinMain) and configuration
        ├── gui.h / .c          Native Win32 GUI window and controls
        ├── weather.h / .c      WeatherData, URL building, fetch, parse
        ├── http.h / .c         libcurl HTTP client
        ├── json.h / .c         cJSON wrappers
        ├── utils.h / .c        Display formatting
        ├── .env.example        API key template
        ├── deps/
        │   ├── libcurl/        Headers, import library, runtime DLL
        │   └── cjson/          cJSON source
```

## Manual build

If you prefer to build without the runner:

```powershell
cd project\weather-cli

gcc -std=c11 -O2 -Wall -Wextra `
    -Ideps\libcurl\include -Ideps\cjson `
    main.c weather.c http.c json.c utils.c gui.c deps\cjson\cJSON.c `
    -Ldeps\libcurl -lcurl `
    -luser32 -lgdi32 -lcomctl32 -lkernel32 `
    -o weather-cli.exe

Copy-Item deps\libcurl\libcurl-x64.dll . -Force
.\weather-cli.exe "London"
```

## Troubleshooting

| Symptom | Fix |
|---|---|
| `run.cmd` is not recognized | Run it from the repository root as `.\run.cmd "London"` |
| PowerShell blocks `.ps1` files | Use `run.cmd`; it bypasses the execution policy for this invocation |
| `gcc was not found` | Install UCRT64 MinGW and add `gcc` to `PATH` |
| `WEATHER_API_KEY is not set` | Create `project\weather-cli\.env` from `.env.example`, or set the environment variable |
| `failed to fetch weather for <city>` | Check the key, city spelling, and internet connection; new keys can take a few minutes to activate |
| `libcurl-x64.dll was not found` | Run `.\run.cmd -Rebuild`, or copy the DLL from `deps\libcurl\` next to the executable |
| Window does not appear | Make sure you are running on Windows; the GUI uses Win32 API |

## Development

- Language: C11, no external build system required.
- UI: Native Win32 API (windows.h, commctrl.h) — no OpenTUI, no npm, no
  external UI frameworks.
- Dependencies are vendored so the repository builds without network access.
- See [`project/PLAN.md`](project/PLAN.md) for design decisions and
  [`project/PHASES.md`](project/PHASES.md) for the implementation log.

## License

No license file is included. Contact the repository owner for permission to
reuse or redistribute this code.
