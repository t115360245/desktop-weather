#include "api_client.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <curl/curl.h>

#include "json_parser.h"

#define API_CONNECT_TIMEOUT_SEC 3L
#define API_REQUEST_TIMEOUT_SEC 5L
#define API_URL_BUFFER_SIZE     512

typedef struct MemoryBuffer {
    char *data;
    size_t size;
} MemoryBuffer;

/* Appends received HTTP payload bytes into a dynamically resized buffer. */
static size_t write_callback(char *contents, size_t size, size_t nmemb, void *userp) {
    MemoryBuffer *mem = (MemoryBuffer *)userp;
    size_t total_size = 0;
    char *ptr = NULL;

    if (contents == NULL || mem == NULL) {
        return 0;
    }

    if (size != 0 && nmemb > SIZE_MAX / size) {
        return 0;
    }
    total_size = size * nmemb;

    /* Guard against overflow when reserving space for the null terminator. */
    if (total_size > SIZE_MAX - mem->size - 1) {
        return 0;
    }

    ptr = (char *)realloc(mem->data, mem->size + total_size + 1);
    if (ptr == NULL) {
        return 0;
    }

    mem->data = ptr;
    memcpy(mem->data + mem->size, contents, total_size);
    mem->size += total_size;
    mem->data[mem->size] = '\0';

    return total_size;
}

int api_http_get(const char *url, char **out_body, long *out_http_code) {
    CURL *curl = NULL;
    CURLcode res = CURLE_OK;
    long http_code = 0;
    MemoryBuffer chunk = {0};

    if (url == NULL || url[0] == '\0' || out_body == NULL) {
        return -1;
    }

    *out_body = NULL;
    if (out_http_code != NULL) {
        *out_http_code = 0;
    }

    chunk.data = (char *)malloc(1);
    if (chunk.data == NULL) {
        return -1;
    }
    chunk.data[0] = '\0';
    chunk.size = 0;

    curl = curl_easy_init();
    if (curl == NULL) {
        free(chunk.data);
        return -1;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "DesktopWeatherWidget/1.0");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, API_CONNECT_TIMEOUT_SEC);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, API_REQUEST_TIMEOUT_SEC);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

    res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        curl_easy_cleanup(curl);
        free(chunk.data);
        return -1;
    }

    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_easy_cleanup(curl);

    if (out_http_code != NULL) {
        *out_http_code = http_code;
    }
    *out_body = chunk.data;

    return 0;
}

int api_fetch_city_coords(const char *city, double *lat, double *lon) {
    char url[API_URL_BUFFER_SIZE];
    int written = 0;
    char *body = NULL;
    long http_code = 0;
    int rc = -1;

    if (city == NULL || city[0] == '\0' || lat == NULL || lon == NULL) {
        return -1;
    }

    written = snprintf(
        url,
        sizeof(url),
        "https://geocoding-api.open-meteo.com/v1/search?name=%s&count=1",
        city
    );
    if (written < 0 || (size_t)written >= sizeof(url)) {
        return -1;
    }

    if (api_http_get(url, &body, &http_code) != 0) {
        return -1;
    }

    if (http_code != 200 || body == NULL || body[0] == '\0') {
        free(body);
        return -1;
    }

    rc = parse_geocoding_json(body, lat, lon);
    free(body);

    return rc;
}
