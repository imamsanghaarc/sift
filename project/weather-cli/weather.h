#ifndef WEATHER_H
#define WEATHER_H

typedef struct {
    char     city[64];
    double   temp;            /* Celsius */
    double   feels_like;
    int      humidity;       /* percent */
    double   wind_speed;     /* km/h */
    char     description[128]; /* e.g. "clear sky" */
} WeatherData;

WeatherData *fetch_weather(const char *city, const char *api_key);
WeatherData *parse_weather(const char *json, const char *city);

#endif
