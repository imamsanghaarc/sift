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
        "apikey=%s&details=true", location_key, api_key);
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
 *   [{"WeatherText":"Hazy","Temperature":{"Metric":{"Value":24,"Unit":"C"}},
 *     "RealFeelTemperature":{"Metric":{"Value":26,"Unit":"C"}},
 *     "RealFeelTemperatureShade":{"Metric":{"Value":22,"Unit":"C"}},
 *     "UVIndex":{"Value":1.9},"RelativeHumidity":25,
 *     "IndoorRelativeHumidity":43,"Wind":{"Speed":{"Metric":{"Value":11}}},
 *     "WindGust":{"Speed":{"Metric":{"Value":22}}},
 *     "DewPoint":{"Metric":{"Value":1}},"Pressure":{"Metric":{"Value":1014}},
 *     "CloudCover":51,"Visibility":{"Metric":{"Value":11}},
 *     "Ceiling":{"Metric":{"Value":9100}}},...]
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
                w->provider = PROVIDER_ACCUWEATHER;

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

                /* RealFeel® temperature */
                cJSON *real_feel_obj = cJSON_GetObjectItem(item, "RealFeelTemperature");
                if (real_feel_obj) {
                    cJSON *metric = cJSON_GetObjectItem(real_feel_obj, "Metric");
                    if (metric) {
                        cJSON *val = cJSON_GetObjectItem(metric, "Value");
                        if (val) w->real_feel = val->valuedouble;
                    }
                }

                /* RealFeel Shade™ temperature */
                cJSON *real_feel_shade_obj = cJSON_GetObjectItem(item, "RealFeelTemperatureShade");
                if (real_feel_shade_obj) {
                    cJSON *metric = cJSON_GetObjectItem(real_feel_shade_obj, "Metric");
                    if (metric) {
                        cJSON *val = cJSON_GetObjectItem(metric, "Value");
                        if (val) w->real_feel_shade = val->valuedouble;
                    }
                }

                /* UV Index */
                cJSON *uv_obj = cJSON_GetObjectItem(item, "UVIndex");
                if (uv_obj) {
                    cJSON *uv_val = cJSON_GetObjectItem(uv_obj, "Value");
                    if (uv_val) w->uv_index = uv_val->valuedouble;
                }

                /* Humidity percent */
                cJSON *hum = cJSON_GetObjectItem(item, "RelativeHumidity");
                if (hum) w->humidity = hum->valueint;

                /* Indoor humidity percent */
                cJSON *indoor_hum = cJSON_GetObjectItem(item, "IndoorRelativeHumidity");
                if (indoor_hum) w->indoor_humidity = indoor_hum->valueint;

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

                /* Wind gusts in km/h */
                cJSON *gust_obj = cJSON_GetObjectItem(item, "WindGust");
                if (gust_obj) {
                    cJSON *speed_obj = cJSON_GetObjectItem(gust_obj, "Speed");
                    if (speed_obj) {
                        cJSON *metric = cJSON_GetObjectItem(speed_obj, "Metric");
                        if (metric) {
                            cJSON *gust_val = cJSON_GetObjectItem(metric, "Value");
                            if (gust_val) w->wind_gusts = gust_val->valuedouble;
                        }
                    }
                }

                /* Dew point */
                cJSON *dew_obj = cJSON_GetObjectItem(item, "DewPoint");
                if (dew_obj) {
                    cJSON *metric = cJSON_GetObjectItem(dew_obj, "Metric");
                    if (metric) {
                        cJSON *dew_val = cJSON_GetObjectItem(metric, "Value");
                        if (dew_val) w->dew_point = dew_val->valuedouble;
                    }
                }

                /* Pressure in mb */
                cJSON *press_obj = cJSON_GetObjectItem(item, "Pressure");
                if (press_obj) {
                    cJSON *metric = cJSON_GetObjectItem(press_obj, "Metric");
                    if (metric) {
                        cJSON *press_val = cJSON_GetObjectItem(metric, "Value");
                        if (press_val) w->pressure = press_val->valuedouble;
                    }
                }

                /* Cloud cover percent */
                cJSON *cloud_obj = cJSON_GetObjectItem(item, "CloudCover");
                if (cloud_obj) w->cloud_cover = cloud_obj->valueint;

                /* Visibility in km */
                cJSON *vis_obj = cJSON_GetObjectItem(item, "Visibility");
                if (vis_obj) {
                    cJSON *metric = cJSON_GetObjectItem(vis_obj, "Metric");
                    if (metric) {
                        cJSON *vis_val = cJSON_GetObjectItem(metric, "Value");
                        if (vis_val) w->visibility = vis_val->valuedouble;
                    }
                }

                /* Cloud ceiling in meters */
                cJSON *ceil_obj = cJSON_GetObjectItem(item, "Ceiling");
                if (ceil_obj) {
                    cJSON *metric = cJSON_GetObjectItem(ceil_obj, "Metric");
                    if (metric) {
                        cJSON *ceil_val = cJSON_GetObjectItem(metric, "Value");
                        if (ceil_val) w->cloud_ceiling = ceil_val->valuedouble;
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
