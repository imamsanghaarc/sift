# weather-cli

A small Windows command-line weather app written in C. It fetches current weather
from [OpenWeatherMap](https://openweathermap.org/) and renders it with an
[OpenTUI](https://opentui.com/) scene.

## Features

- Current weather for any city: temperature, feels-like, humidity, wind speed, and condition description.
- OpenTUI-based display (box + text scene rendered to the terminal).
- Interactive city switching without restarting the program.
- Metric units (`units=metric`): °C and km/h.
- API key is read from the `WEATHER_API_KEY` environment variable; it is never stored in the binary.

## Requirements

- Windows x86_64.
- A C11 compiler. This project was built with the UCRT64 `gcc` (`E:\ucrt64\bin\gcc.exe`).
- PowerShell (for the build commands below).
- An OpenWeatherMap API key: <https://home.openweathermap.org/api_keys>.

All third-party code is already vendored in this folder:

| Dependency | Location |
|---|---|
| libcurl 8.24.0 (win64-mingw) | `deps/libcurl/` (`include/`, `libcurl.dll.a`, `libcurl-x64.dll`) |
| cJSON | `deps/cjson/` (`cJSON.h`, `cJSON.c`) |
| OpenTUI 0.9.17 (`@opentui/core-win32-x64`) | `node_modules/@opentui/core-win32-x64/` (`opentui.h`, `opentui.lib`, `opentui.dll`) |

## Build

Run the following from the `weather-cli` directory:

```powershell
gcc -std=c11 -O2 -Ideps\libcurl\include -Ideps\cjson -Inode_modules\@opentui\core-win32-x64 `
    main.c weather.c http.c json.c utils.c tui.c deps\cjson\cJSON.c `
    -Ldeps\libcurl -lcurl `
    -Lnode_modules\@opentui\core-win32-x64 -l:opentui.lib `
    -o weather-cli.exe
```

> `-l:opentui.lib` is required: MinGW's normal `-lopentui` lookup only searches for
> `libopentui.dll.a`, `libopentui.a`, etc., and would miss the MSVC-style
> `opentui.lib` import library.

Copy the runtime DLLs next to the executable:

```powershell
Copy-Item deps\libcurl\libcurl-x64.dll . -Force
Copy-Item node_modules\@opentui\core-win32-x64\opentui.dll . -Force
```

`weather-cli.exe`, `libcurl-x64.dll`, and `opentui.dll` must stay in the same
folder.

## Run

Set your API key for the current PowerShell session, then pass a city:

```powershell
$env:WEATHER_API_KEY = "your-openweathermap-api-key"
.\weather-cli.exe "London"
```

For a permanent user-level variable:

```powershell
[Environment]::SetEnvironmentVariable("WEATHER_API_KEY", "your-key", "User")
```

### Key bindings

After the weather frame is drawn, a prompt showing the current city appears below
it, e.g. `City [London] (type name + Enter, 'r' refresh, 'q' quit):`:

| Input | Action |
|---|---|
| Type a city name + **Enter** | Fetch and display weather for that city |
| **Enter** on an empty line, or `r` | Refresh the current city |
| `q` | Quit |

Example card:

```
┌──────────────────────────────────────────────────────────────────────────────┐
│City: London                                                                  │
│Temp: 7.5°C                                                                   │
│Feels like: 4.4°C                                                             │
│Humidity: 71%                                                                 │
│Wind: 16.7 km/h                                                               │
│Description: clear sky                                                        │
└──────────────────────────────────────────────────────────────────────────────┘
```

## Project layout

```
weather-cli/
├── main.c          Entry point: city argument + WEATHER_API_KEY + tui_run()
├── weather.h/c     WeatherData, URL building, fetch_weather, parse_weather
├── http.h/c        http_get() using libcurl
├── json.h/c        cJSON parse/free wrappers
├── utils.h/c       format_weather_text()
├── tui.h/c         OpenTUI context/session/scene, frame rendering, input loop
├── deps/
│   ├── libcurl/    libcurl headers, import library, runtime DLL
│   └── cjson/      cJSON.h, cJSON.c
└── node_modules/
    └── @opentui/core-win32-x64/   OpenTUI header, import library, runtime DLL
```

### Data flow

1. `main.c` reads the city argument and `WEATHER_API_KEY`.
2. `weather.c` builds the request URL (`build_url`), calls `http_get`, and parses the JSON body (`parse_weather`) into a `WeatherData`.
3. `utils.c` formats the fields into display text.
4. `tui.c` updates the OpenTUI text node and commits/drains the frame to stdout for each request.

## Error handling

- No city argument → usage message, exit code 1.
- `WEATHER_API_KEY` unset or empty → error message, exit code 1.
- Network failure or non-JSON response → `failed to fetch weather for <city>`; the program exits if no frame has been shown yet.
- OpenWeatherMap error payloads (`"cod": 401`, `"cod": "404"`, …) are rejected instead of being displayed as zeroed weather.
- A response without `main.temp` is treated as invalid.

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `error: WEATHER_API_KEY is not set` | Set the environment variable and restart the terminal, or use the `$env:` command above. |
| `failed to fetch weather for <city>` | Check the API key, city spelling, and internet connection. A new OpenWeatherMap key can take a few minutes to activate. |
| `The code execution cannot proceed because libcurl-x64.dll was not found` | Copy `libcurl-x64.dll` next to `weather-cli.exe`. |
| Same error for `opentui.dll` | Copy `opentui.dll` from `node_modules/@opentui/core-win32-x64/`. |
| Linker cannot find `-lopentui` | Use `-l:opentui.lib` exactly as shown in the build command. |
| Garbled box characters | Use Windows Terminal or another UTF-8 capable terminal; the display uses `°` and box-drawing characters. |

## Notes

- OpenTUI renders the weather card; the city prompt is a line-based console loop, which
  keeps the program dependency-free on the input side while still satisfying the
  type-city / `r` / `q` interaction model.
- The OpenTUI C API is experimental; this project targets `OT_CONTEXT_ABI_VERSION == 2`.
- Units are fixed to metric in the request URL: temperature in °C and wind converted from m/s to km/h.
