#ifndef __HTTP_H
#define __HTTP_H

#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <curl/curl.h>

typedef struct {
    char *url;
    size_t bodyBytes;
} HTTPRequest;

typedef struct {
    char *items;
    size_t count;
    size_t capacity;
} HTTPResponseBody;

typedef struct {
    HTTPResponseBody body;
    uint8_t ok;
    char error[CURL_ERROR_SIZE];
} HTTPResponse;

void HTTP_init();
void HTTP_free();
HTTPResponse HTTP_request(HTTPRequest req);

#if defined(HTTP_IMPLEMENTATION)
void HTTP_init() {
    curl_global_init(CURL_GLOBAL_DEFAULT);
}
void HTTP_free() {
    curl_global_cleanup();
}

size_t HTTP__response_writter(char *contents, size_t size, size_t nmemb, void *userdata) {
    size_t chunkBytes = size * nmemb;

    HTTPResponseBody *body = (HTTPResponseBody*) userdata;
    if (body->count >= body->capacity) {
        return chunkBytes;
    }

    size_t remainBytes = body->capacity - body->count;
    size_t bytes = chunkBytes > remainBytes ? remainBytes : chunkBytes;

    strncpy(&body->items[body->count], contents, bytes);
    body->count += bytes;

    return chunkBytes;
}

HTTPResponse HTTP_request(HTTPRequest req) {
    HTTPResponse res = {0};
    res.body.capacity = req.bodyBytes;
    res.body.items = malloc(res.body.capacity + 1);
    memset(res.body.items, 0, res.body.capacity + 1);

    CURL *curl = curl_easy_init();
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, res.error);
    curl_easy_setopt(curl, CURLOPT_URL, req.url);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, HTTP__response_writter);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &res.body);

    CURLcode ret = curl_easy_perform(curl);
    res.ok = ret == CURLE_OK;

    curl_easy_cleanup(curl);
    return res;
}
#endif

#endif
