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
} WeatherData;

WeatherData *fetch_weather(const char *city, const char *api_key);
WeatherData *parse_weather(const char *json, const char *city);
WeatherData *fetch_weather_accuweather(const char *city, const char *api_key);

#endif
