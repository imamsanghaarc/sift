#ifndef GUI_H
#define GUI_H

/* Run the native Windows GUI weather app.
 * owm_key: OpenWeatherMap API key.
 * accu_key: AccuWeather API key.
 * initial_city: city to show first (may be empty).
 * Returns 0 on success, nonzero on failure. */
int gui_run(const char *owm_key, const char *accu_key, const char *initial_city);

#endif
