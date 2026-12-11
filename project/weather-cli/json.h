#ifndef JSON_H
#define JSON_H

/* Parse a JSON document (cJSON) into a cJSON object.
 * Returns 0 on success, -1 on failure. */
int json_parse(const char *json, void **out);

/* Free a cJSON document created by json_parse. */
void json_free(void *root);

#endif
