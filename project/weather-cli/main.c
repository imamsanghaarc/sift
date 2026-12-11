#include <stdio.h>
#include <stdlib.h>
#include "tui.h"

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "usage: weather-cli \"CityName\"\n");
        return 1;
    }
    const char *city = argv[1];

    const char *api_key = getenv("WEATHER_API_KEY");
    if (!api_key || api_key[0] == '\0') {
        fprintf(stderr, "error: WEATHER_API_KEY is not set\n");
        return 1;
    }

    return tui_run(api_key, city);
}
