#ifndef WEATHER_H
#define WEATHER_H

typedef enum {
    PROVIDER_OPENWEATHER = 0,
    PROVIDER_ACCUWEATHER = 1
} WeatherProvider;

typedef struct {
    char     city[64];
    double   temp;            /* Celsius */
    double   feels_like;
    int      humidity;       /* percent */
    double   wind_speed;     /* km/h */
    char     description[128]; /* e.g. "clear sky" */
    int      provider;        /* WeatherProvider value */

    /* AccuWeather-specific fields */
    double   real_feel;           /* RealFeel® temperature */
    double   real_feel_shade;     /* RealFeel Shade™ temperature */
    double   uv_index;            /* Max UV Index */
    double   wind_gusts;          /* km/h */
    int      indoor_humidity;     /* percent */
    double   dew_point;           /* Celsius */
    double   pressure;            /* mb */
    int      cloud_cover;         /* percent */
    double   visibility;          /* km */
    double   cloud_ceiling;       /* meters */
} WeatherData;

WeatherData *fetch_weather(const char *city, const char *api_key);
WeatherData *parse_weather(const char *json, const char *city);
WeatherData *fetch_weather_accuweather(const char *city, const char *api_key);

#endif
