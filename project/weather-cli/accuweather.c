#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "accuweather.h"
#include "weather.h"
#include "http.h"
#include "json.h"
#include "cJSON.h"

/* Build the AccuWeather location search URL.
 * Returns heap-allocated URL (caller frees) or NULL on allocation failure. */
static char *build_search_url(const char *city, const char *api_key) {
    size_t n = strlen(city) + strlen(api_key) + 160;
    char *url = malloc(n);
    if (!url) return NULL;

    char *q = malloc(strlen(city) + 1);
    if (!q) { free(url); return NULL; }
    for (size_t i = 0; city[i]; i++) q[i] = (city[i] == ' ') ? '+' : city[i];
    q[strlen(city)] = '\0';

    snprintf(url, n,
        "https://dataservice.accuweather.com/locations/v1/cities/search?"
        "apikey=%s&q=%s", api_key, q);
    free(q);
    return url;
}

/* Build the AccuWeather current conditions URL.
 * location_key: the AccuWeather location key for the city.
 * api_key: AccuWeather API key.
 * Returns heap-allocated URL (caller frees) or NULL on allocation failure. */
static char *build_conditions_url(const char *location_key, const char *api_key) {
    size_t n = strlen(location_key) + strlen(api_key) + 160;
    char *url = malloc(n);
    if (!url) return NULL;

    snprintf(url, n,
        "https://dataservice.accuweather.com/currentconditions/v1/%s?"
        "apikey=%s", location_key, api_key);
    return url;
}

/* Extract the location key from the AccuWeather search response.
 * Response is a JSON array like:
 *   [{"Key":"215758","LocalizedName":"Karachi","Country":{"LocalizedName":"Pakistan"},...},...]
 * Returns heap-allocated key string (caller frees) or NULL if not found. */
static char *extract_location_key(const char *json) {
    void *root_ptr;
    if (json_parse(json, &root_ptr) != 0) return NULL;

    cJSON *root = (cJSON *)root_ptr;
    char *key = NULL;

    if (cJSON_IsArray(root)) {
        cJSON *item = root->child;
        if (item) {
            cJSON *key_item = cJSON_GetObjectItem(item, "Key");
            if (key_item && key_item->valuestring) {
                key = strdup(key_item->valuestring);
            }
        }
    }

    json_free(root_ptr);
    return key;
}

/* Parse AccuWeather current conditions response into WeatherData.
 * Response is a JSON array like:
 *   [{"WeatherText":"Hazy","Temperature":{"Metric":{"Value":24,"Unit":"C"}},"RelativeHumidity":25,...}]
 */
static WeatherData *parse_accuweather_conditions(const char *json, const char *city) {
    void *root_ptr;
    if (json_parse(json, &root_ptr) != 0) return NULL;

    cJSON *root = (cJSON *)root_ptr;
    WeatherData *w = NULL;

    if (cJSON_IsArray(root)) {
        cJSON *item = root->child;
        if (item) {
            w = calloc(1, sizeof(WeatherData));
            if (w) {
                strncpy(w->city, city, sizeof(w->city) - 1);

                /* Weather description */
                cJSON *text = cJSON_GetObjectItem(item, "WeatherText");
                if (text && text->valuestring)
                    strncpy(w->description, text->valuestring,
                            sizeof(w->description) - 1);

                /* Temperature in Celsius */
                cJSON *temp_obj = cJSON_GetObjectItem(item, "Temperature");
                if (temp_obj) {
                    cJSON *metric = cJSON_GetObjectItem(temp_obj, "Metric");
                    if (metric) {
                        cJSON *temp_val = cJSON_GetObjectItem(metric, "Value");
                        if (temp_val) w->temp = temp_val->valuedouble;
                    }
                }

                /* Humidity percent */
                cJSON *hum = cJSON_GetObjectItem(item, "RelativeHumidity");
                if (hum) w->humidity = hum->valueint;

                /* Wind speed in km/h */
                cJSON *wind_obj = cJSON_GetObjectItem(item, "Wind");
                if (wind_obj) {
                    cJSON *speed_obj = cJSON_GetObjectItem(wind_obj, "Speed");
                    if (speed_obj) {
                        cJSON *metric = cJSON_GetObjectItem(speed_obj, "Metric");
                        if (metric) {
                            cJSON *speed_val = cJSON_GetObjectItem(metric, "Value");
                            if (speed_val) w->wind_speed = speed_val->valuedouble;
                        }
                    }
                }
            }
        }
    }

    json_free(root_ptr);
    return w;
}

WeatherData *fetch_weather_accuweather(const char *city, const char *api_key) {
    if (!city || !api_key) return NULL;

    /* Step 1: Search for the city to get the location key */
    char *search_url = build_search_url(city, api_key);
    if (!search_url) return NULL;

    char *err_msg = NULL;
    char *search_json = http_get(search_url, &err_msg);
    free(search_url);
    if (!search_json) {
        fprintf(stderr, "AccuWeather search failed: %s\n", err_msg ? err_msg : "unknown");
        free(err_msg);
        return NULL;
    }
    free(err_msg);

    char *location_key = extract_location_key(search_json);
    free(search_json);
    if (!location_key) {
        fprintf(stderr, "AccuWeather: city '%s' not found\n", city);
        return NULL;
    }

    /* Step 2: Get current conditions for the location key */
    char *conditions_url = build_conditions_url(location_key, api_key);
    free(location_key);
    if (!conditions_url) return NULL;

    err_msg = NULL;
    char *conditions_json = http_get(conditions_url, &err_msg);
    free(conditions_url);
    if (!conditions_json) {
        fprintf(stderr, "AccuWeather conditions failed: %s\n", err_msg ? err_msg : "unknown");
        free(err_msg);
        return NULL;
    }
    free(err_msg);

    WeatherData *w = parse_accuweather_conditions(conditions_json, city);
    free(conditions_json);
    return w;
}
