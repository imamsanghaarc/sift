#ifndef GUI_H
#define GUI_H

/* Run the native Windows GUI weather app.
 * api_key: OpenWeatherMap API key.
 * initial_city: city to show first (may be empty).
 * Returns 0 on success, nonzero on failure. */
int gui_run(const char *api_key, const char *initial_city);

#endif
