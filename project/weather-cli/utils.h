#ifndef UTILS_H
#define UTILS_H

#include "weather.h"

/* Format a WeatherData into a display string (used by the TUI). */
const char *format_weather_text(const WeatherData *w);

#endif
