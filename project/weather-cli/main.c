#include <windows.h>
#include <stdlib.h>
#include "gui.h"

/* LOCAL ONLY — do not commit or push this file with a real key.
 * Fallback API key used when WEATHER_API_KEY is not set in the environment. */
#define WEATHER_API_KEY_FALLBACK "4bdb7240601df5c54d81e0f2d2b48cdc"

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)nCmdShow;

    /* Parse the command line: skip the program name, then skip spaces,
     * everything after is the optional initial city. */
    char *cmd = lpCmdLine;
    while (*cmd && *cmd != ' ') cmd++;
    while (*cmd == ' ') cmd++;

    const char *city = *cmd ? cmd : "";

    const char *api_key = getenv("WEATHER_API_KEY");
    if (!api_key || api_key[0] == '\0') {
        api_key = WEATHER_API_KEY_FALLBACK;
    }

    return gui_run(api_key, city);
}
