#ifndef HTTP_H
#define HTTP_H

/* Fetch the given URL and return the response body as a malloc'd string,
 * or NULL on failure. On failure, err_msg is set to a human-readable
 * error string (caller frees) or NULL if err_msg is NULL. */
char *http_get(const char *url, char **err_msg);

#endif
