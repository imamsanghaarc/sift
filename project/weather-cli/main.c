#include <stdio.h>
#include <stdlib.h>
#include "tui.h"

#ifdef _WIN32
#include <windows.h>
#endif

/* LOCAL ONLY — do not commit or push this file with a real key.
 * Fallback API key used when WEATHER_API_KEY is not set in the environment. */
#define WEATHER_API_KEY_FALLBACK "330249296c2cd56302236492da5e8ce7"

int main(int argc, char *argv[]) {
#ifdef _WIN32
    /* Enable ANSI/VT escape code processing so OpenTUI colors and borders
     * render correctly in Windows Terminal, CMD, and PowerShell. */
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD mode = 0;
        if (GetConsoleMode(hOut, &mode)) {
            mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, mode);
        }
    }
#endif

    /* City is optional. When omitted, the TUI opens with a blank prompt so
     * the user can type a city and press Enter to fetch it. */
    const char *city = argc >= 2 ? argv[1] : "";

    const char *api_key = getenv("WEATHER_API_KEY");
    if (!api_key || api_key[0] == '\0') {
        api_key = WEATHER_API_KEY_FALLBACK;
        fprintf(stderr, "notice: WEATHER_API_KEY not set; using local fallback\n");
    }

    return tui_run(api_key, city);
}
