#include <windows.h>
#include <stdlib.h>
#include "gui.h"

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
    const char *accu_key = getenv("ACCUWEATHER_API_KEY");

    return gui_run(owm_key, accu_key, city);
}
