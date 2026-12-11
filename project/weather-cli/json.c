#include <stdlib.h>
#include "json.h"
#include "cJSON.h"

int json_parse(const char *json, void **out) {
    if (!json || !out) return -1;
    cJSON *root = cJSON_Parse(json);
    if (!root) return -1;
    *out = root;
    return 0;
}

void json_free(void *root) {
    if (root) cJSON_Delete((cJSON *)root);
}
