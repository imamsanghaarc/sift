#ifndef TUI_H
#define TUI_H

/* Run the interactive weather TUI.
 * api_key: OpenWeatherMap API key.
 * initial_city: city to show first.
 * Returns 0 on success, nonzero on failure. */
int tui_run(const char *api_key, const char *initial_city);

#endif
