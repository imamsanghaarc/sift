#include <stdio.h>
#include <stdlib.h>
#include "tui.h"

int main(int argc, char *argv[]) {
    /* City is optional. When omitted, the TUI opens with a blank prompt so
     * the user can type a city and press Enter to fetch it. */
    const char *city = argc >= 2 ? argv[1] : "";

    const char *api_key = getenv("WEATHER_API_KEY");
    if (!api_key || api_key[0] == '\0') {
        fprintf(stderr, "error: WEATHER_API_KEY is not set\n");
        return 1;
    }

    return tui_run(api_key, city);
}
