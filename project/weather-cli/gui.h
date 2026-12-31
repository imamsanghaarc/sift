#ifndef GUI_H
#define GUI_H

/* Run the native Windows GUI.
 * owm_key:   OpenWeatherMap API key (unused - AccuWeather only now, kept for signature compatibility)
 * accu_key:  AccuWeather API key
 * initial_city: city to fetch on startup (may be empty)
 * Returns the WinMain exit code.
 */
int gui_run(const char *owm_key, const char *accu_key, const char *initial_city);

#endif