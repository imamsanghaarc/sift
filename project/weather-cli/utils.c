#include <stdio.h>
#include "utils.h"

const char *format_weather_text(const WeatherData *w) {
    static char buf[512];
    snprintf(buf, sizeof(buf),
             "City: %s\nTemp: %.1f°C\nFeels like: %.1f°C\nHumidity: %d%%\nWind: %.1f km/h\nDescription: %s",
             w->city, w->temp, w->feels_like, w->humidity, w->wind_speed, w->description);
    return buf;
}
