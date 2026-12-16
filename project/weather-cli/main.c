#include <windows.h>
#include <stdlib.h>
#include "gui.h"

/* LOCAL ONLY — API keys used when environment variables are not set.
 * These are checked into the repo for convenience; for production use
 * set WEATHER_API_KEY and ACCUWEATHER_API_KEY environment variables instead. */
#define WEATHER_API_KEY_FALLBACK "4bdb7240601df5c54d81e0f2d2b48cdc"
#define ACCUWEATHER_API_KEY_FALLBACK "zpka_d960513630344d0cbd878d30093442a3_5ac844a7"

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)nCmdShow;

    /* lpCmdLine does NOT include the program name. It starts directly with
     * the arguments. Skip leading spaces, everything after is the city. */
    char *cmd = lpCmdLine;
    while (*cmd == ' ') cmd++;

    const char *city = *cmd ? cmd : "";

    const char *owm_key = getenv("WEATHER_API_KEY");
    if (!owm_key || owm_key[0] == '\0') {
        owm_key = WEATHER_API_KEY_FALLBACK;
    }

    const char *accu_key = getenv("ACCUWEATHER_API_KEY");
    if (!accu_key || accu_key[0] == '\0') {
        accu_key = ACCUWEATHER_API_KEY_FALLBACK;
    }

    return gui_run(owm_key, accu_key, city);
}
