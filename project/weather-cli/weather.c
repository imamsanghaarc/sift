#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "weather.h"
#include "http.h"
#include "json.h"
#include "cJSON.h"

/* Build the OpenWeatherMap URL for the given city and API key.
 * Spaces in the city are replaced with '+' (URL encoding). */
static char *build_url(const char *city, const char *api_key) {
    size_t n = strlen(city) + strlen(api_key) + 160;
    char *url = malloc(n);
    if (!url) return NULL;

    char *q = malloc(strlen(city) + 1);
    if (!q) { free(url); return NULL; }
    for (size_t i = 0; city[i]; i++) q[i] = (city[i] == ' ') ? '+' : city[i];
    q[strlen(city)] = '\0';

    snprintf(url, n, "https://api.openweathermap.org/data/2.5/weather?q=%s&units=metric&appid=%s", q, api_key);
    free(q);
    return url;
}

WeatherData *fetch_weather(const char *city, const char *api_key) {
    char *url = build_url(city, api_key);
    if (!url) return NULL;

    char *err_msg = NULL;
    char *json = http_get(url, &err_msg);
    free(url);
    if (!json) {
        fprintf(stderr, "OpenWeatherMap fetch failed: %s\n", err_msg ? err_msg : "unknown");
        free(err_msg);
        return NULL;
    }
    free(err_msg);

    WeatherData *w = parse_weather(json, city);
    free(json);
    return w;
}

WeatherData *parse_weather(const char *json, const char *city) {
    void *root_ptr;
    if (json_parse(json, &root_ptr) != 0) return NULL;

    cJSON *root = (cJSON *)root_ptr;

    /* Reject API error responses such as
     * {"cod":401,"message":"Invalid API key ..."} or {"cod":"404",...}. */
    cJSON *cod = cJSON_GetObjectItem(root, "cod");
    if (cod) {
        int ok = 0;
        if (cJSON_IsNumber(cod)) ok = (cod->valueint == 200);
        else if (cJSON_IsString(cod) && cod->valuestring) ok = (strcmp(cod->valuestring, "200") == 0);
        if (!ok) { json_free(root_ptr); return NULL; }
    }

    /* A successful response must contain main.temp. */
    cJSON *main = cJSON_GetObjectItem(root, "main");
    cJSON *temp = main ? cJSON_GetObjectItem(main, "temp") : NULL;
    if (!temp || !cJSON_IsNumber(temp)) { json_free(root_ptr); return NULL; }

    WeatherData *w = calloc(1, sizeof(WeatherData));
    if (!w) { json_free(root_ptr); return NULL; }

    strncpy(w->city, city, sizeof(w->city) - 1);

    /* main: temp, feels_like, humidity */
    w->temp = temp->valuedouble;
    cJSON *feels = cJSON_GetObjectItem(main, "feels_like");
    if (feels) w->feels_like = feels->valuedouble;
    cJSON *hum = cJSON_GetObjectItem(main, "humidity");
    if (hum) w->humidity = hum->valueint;

    /* weather[0].description */
    cJSON *weather_arr = cJSON_GetObjectItem(root, "weather");
    if (weather_arr && weather_arr->child) {
        cJSON *w0 = weather_arr->child; /* weather[0] object */
        cJSON *desc = cJSON_GetObjectItem(w0, "description");
        if (desc && desc->valuestring)
            strncpy(w->description, desc->valuestring, sizeof(w->description) - 1);
    }

    /* wind.speed */
    cJSON *wind = cJSON_GetObjectItem(root, "wind");
    if (wind) {
        cJSON *speed = cJSON_GetObjectItem(wind, "speed");
        /* API returns m/s for metric units; display km/h. */
        if (speed) w->wind_speed = speed->valuedouble * 3.6;
    }

    json_free(root_ptr);
    return w;
}
