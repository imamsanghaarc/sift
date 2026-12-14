#ifndef ACCUWEATHER_H
#define ACCUWEATHER_H

#include "weather.h"

/* Fetch current weather from AccuWeather.
 * city: city name to look up.
 * api_key: AccuWeather API key.
 * Returns WeatherData* on success (caller frees), NULL on failure.
 * AccuWeather requires a two-step process:
 *   1. Search city -> get location key
 *   2. Get current conditions for that location key.
 */
WeatherData *fetch_weather_accuweather(const char *city, const char *api_key);

#endif
