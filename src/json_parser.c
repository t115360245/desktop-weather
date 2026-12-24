#include "json_parser.h"

#include <stddef.h>

#include "cJSON.h"

int parse_geocoding_json(const char *json_str, double *lat, double *lon) {
    cJSON *root = NULL;
    const cJSON *results = NULL;
    const cJSON *first = NULL;
    const cJSON *lat_item = NULL;
    const cJSON *lon_item = NULL;

    if (json_str == NULL || json_str[0] == '\0' || lat == NULL || lon == NULL) {
        return -1;
    }

    root = cJSON_Parse(json_str);
    if (root == NULL) {
        return -1;
    }

    results = cJSON_GetObjectItemCaseSensitive(root, "results");
    if (!cJSON_IsArray(results) || cJSON_GetArraySize(results) <= 0) {
        cJSON_Delete(root);
        return -1;
    }

    first = cJSON_GetArrayItem(results, 0);
    if (!cJSON_IsObject(first)) {
        cJSON_Delete(root);
        return -1;
    }

    lat_item = cJSON_GetObjectItemCaseSensitive(first, "latitude");
    lon_item = cJSON_GetObjectItemCaseSensitive(first, "longitude");
    if (!cJSON_IsNumber(lat_item) || !cJSON_IsNumber(lon_item)) {
        cJSON_Delete(root);
        return -1;
    }

    *lat = lat_item->valuedouble;
    *lon = lon_item->valuedouble;

    cJSON_Delete(root);
    return 0;
}
