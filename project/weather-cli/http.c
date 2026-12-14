#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include "http.h"

typedef struct {
    char *data;
    size_t size;
    size_t capacity;
} buffer;

static size_t write_callback(void *ptr, size_t size, size_t nmemb, void *userdata) {
    buffer *b = (buffer *)userdata;
    size_t chunk = size * nmemb;
    if (b->size + chunk + 1 > b->capacity) {
        size_t newcap = b->capacity ? b->capacity * 2 : 1024;
        while (newcap < b->size + chunk + 1) newcap *= 2;
        char *nd = realloc(b->data, newcap);
        if (!nd) return 0;
        b->data = nd;
        b->capacity = newcap;
    }
    memcpy(b->data + b->size, ptr, chunk);
    b->size += chunk;
    b->data[b->size] = '\0';
    return chunk;
}

/* Returns the fetched body (caller frees) or NULL on failure.
 * On failure, err_msg is set to a human-readable error string (caller frees). */
char *http_get(const char *url, char **err_msg) {
    if (err_msg) *err_msg = NULL;

    CURL *curl = curl_easy_init();
    if (!curl) {
        if (err_msg) *err_msg = strdup("curl_easy_init failed");
        return NULL;
    }
    buffer b = {0};
    CURLcode res;

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &b);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);

    res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        const char *err = curl_easy_strerror(res);
        if (err_msg) *err_msg = strdup(err);
        curl_easy_cleanup(curl);
        free(b.data);
        return NULL;
    }

    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_easy_cleanup(curl);

    if (http_code != 200) {
        if (err_msg) {
            char *msg = malloc(64);
            if (msg) {
                snprintf(msg, 64, "HTTP %ld", http_code);
                *err_msg = msg;
            }
        }
        free(b.data);
        return NULL;
    }

    if (!b.data) {
        b.data = malloc(1);
        if (!b.data) {
            if (err_msg) *err_msg = strdup("out of memory");
            return NULL;
        }
        b.data[0] = '\0';
    }
    return b.data;
}
