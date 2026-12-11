#include <stddef.h>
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

char *http_get(const char *url) {
    CURL *curl = curl_easy_init();
    if (!curl) return NULL;
    buffer b = {0};
    CURLcode res;
    int ok = 1;

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &b);

    res = curl_easy_perform(curl);
    if (res != CURLE_OK || !b.data) ok = 0;
    curl_easy_cleanup(curl);

    if (!ok) {
        free(b.data);
        return NULL;
    }
    if (!b.data) {
        b.data = malloc(1);
        if (!b.data) return NULL;
        b.data[0] = '\0';
    }
    return b.data;
}
