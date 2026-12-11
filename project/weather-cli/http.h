#ifndef HTTP_H
#define HTTP_H

/* Fetch the given URL and return the response body as a malloc'd string,
 * or NULL on failure. */
char *http_get(const char *url);

#endif
