#include "json_parser.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"

#define FORECAST_DAY_COUNT 3

/* Checks whether a JSON item is a finite numeric value. */
static int is_finite_number(const cJSON *item) {
    return cJSON_IsNumber(item) && isfinite(item->valuedouble);
}

/* Checks whether an Open-Meteo response explicitly reports an API error. */
static int has_api_error_flag(const cJSON *root) {
    const cJSON *error_item = cJSON_GetObjectItemCaseSensitive(root, "error");
    return cJSON_IsTrue(error_item);
}

int parse_geocoding_json(const char *json_str, double *lat, double *lon) {
    cJSON *root = NULL;
    const cJSON *results = NULL;
    const cJSON *first = NULL;
    const cJSON *lat_item = NULL;
    const cJSON *lon_item = NULL;
    double parsed_lat = 0.0;
    double parsed_lon = 0.0;

    if (json_str == NULL || json_str[0] == '\0' || lat == NULL || lon == NULL) {
        return -1;
    }

    root = cJSON_Parse(json_str);
    if (!cJSON_IsObject(root) || has_api_error_flag(root)) {
        cJSON_Delete(root);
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
    if (!is_finite_number(lat_item) || !is_finite_number(lon_item)) {
        cJSON_Delete(root);
        return -1;
    }

    parsed_lat = lat_item->valuedouble;
    parsed_lon = lon_item->valuedouble;
    if (parsed_lat < -90.0 || parsed_lat > 90.0 ||
        parsed_lon < -180.0 || parsed_lon > 180.0) {
        cJSON_Delete(root);
        return -1;
    }

    *lat = parsed_lat;
    *lon = parsed_lon;

    cJSON_Delete(root);
    return 0;
}

int parse_forecast_json(const char *json_str, WeatherData *out_data) {
    cJSON *root = NULL;
    const cJSON *lat_item = NULL;
    const cJSON *lon_item = NULL;
    const cJSON *current = NULL;
    const cJSON *temp_item = NULL;
    const cJSON *humidity_item = NULL;
    const cJSON *apparent_item = NULL;
    const cJSON *weather_code_item = NULL;
    const cJSON *wind_item = NULL;
    const cJSON *time_item = NULL;
    const cJSON *daily = NULL;
    const cJSON *daily_time = NULL;
    const cJSON *daily_code = NULL;
    const cJSON *daily_max = NULL;
    const cJSON *daily_min = NULL;
    WeatherData parsed;
    int i = 0;

    if (json_str == NULL || json_str[0] == '\0' || out_data == NULL) {
        return -1;
    }

    memset(&parsed, 0, sizeof(parsed));

    root = cJSON_Parse(json_str);
    if (!cJSON_IsObject(root) || has_api_error_flag(root)) {
        cJSON_Delete(root);
        return -1;
    }

    lat_item = cJSON_GetObjectItemCaseSensitive(root, "latitude");
    lon_item = cJSON_GetObjectItemCaseSensitive(root, "longitude");
    if (is_finite_number(lat_item)) {
        parsed.latitude = lat_item->valuedouble;
    }
    if (is_finite_number(lon_item)) {
        parsed.longitude = lon_item->valuedouble;
    }

    current = cJSON_GetObjectItemCaseSensitive(root, "current");
    if (!cJSON_IsObject(current)) {
        cJSON_Delete(root);
        return -1;
    }

    temp_item = cJSON_GetObjectItemCaseSensitive(current, "temperature_2m");
    humidity_item = cJSON_GetObjectItemCaseSensitive(current, "relative_humidity_2m");
    apparent_item = cJSON_GetObjectItemCaseSensitive(current, "apparent_temperature");
    weather_code_item = cJSON_GetObjectItemCaseSensitive(current, "weather_code");
    wind_item = cJSON_GetObjectItemCaseSensitive(current, "wind_speed_10m");
    time_item = cJSON_GetObjectItemCaseSensitive(current, "time");

    if (!is_finite_number(temp_item) ||
        !is_finite_number(humidity_item) ||
        !is_finite_number(apparent_item) ||
        !is_finite_number(weather_code_item) ||
        !is_finite_number(wind_item)) {
        cJSON_Delete(root);
        return -1;
    }

    if (humidity_item->valuedouble < 0.0 || humidity_item->valuedouble > 100.0) {
        cJSON_Delete(root);
        return -1;
    }

    parsed.temperature = temp_item->valuedouble;
    parsed.humidity = humidity_item->valueint;
    parsed.apparent_temp = apparent_item->valuedouble;
    parsed.weather_code = weather_code_item->valueint;
    parsed.wind_speed = wind_item->valuedouble;

    if (cJSON_IsString(time_item) &&
        time_item->valuestring != NULL &&
        time_item->valuestring[0] != '\0') {
        snprintf(parsed.updated_at, sizeof(parsed.updated_at), "%s", time_item->valuestring);
    }

    daily = cJSON_GetObjectItemCaseSensitive(root, "daily");
    if (!cJSON_IsObject(daily)) {
        cJSON_Delete(root);
        return -1;
    }

    daily_time = cJSON_GetObjectItemCaseSensitive(daily, "time");
    daily_code = cJSON_GetObjectItemCaseSensitive(daily, "weather_code");
    daily_max = cJSON_GetObjectItemCaseSensitive(daily, "temperature_2m_max");
    daily_min = cJSON_GetObjectItemCaseSensitive(daily, "temperature_2m_min");

    if (!cJSON_IsArray(daily_time) || cJSON_GetArraySize(daily_time) < FORECAST_DAY_COUNT ||
        !cJSON_IsArray(daily_code) || cJSON_GetArraySize(daily_code) < FORECAST_DAY_COUNT ||
        !cJSON_IsArray(daily_max) || cJSON_GetArraySize(daily_max) < FORECAST_DAY_COUNT ||
        !cJSON_IsArray(daily_min) || cJSON_GetArraySize(daily_min) < FORECAST_DAY_COUNT) {
        cJSON_Delete(root);
        return -1;
    }

    for (i = 0; i < FORECAST_DAY_COUNT; i++) {
        const cJSON *d_time = cJSON_GetArrayItem(daily_time, i);
        const cJSON *d_code = cJSON_GetArrayItem(daily_code, i);
        const cJSON *d_max = cJSON_GetArrayItem(daily_max, i);
        const cJSON *d_min = cJSON_GetArrayItem(daily_min, i);

        if (!cJSON_IsString(d_time) ||
            d_time->valuestring == NULL ||
            d_time->valuestring[0] == '\0' ||
            !is_finite_number(d_code) ||
            !is_finite_number(d_max) ||
            !is_finite_number(d_min)) {
            cJSON_Delete(root);
            return -1;
        }

        snprintf(parsed.forecast[i].date, sizeof(parsed.forecast[i].date), "%s", d_time->valuestring);
        parsed.forecast[i].weather_code = d_code->valueint;
        parsed.forecast[i].temp_max = d_max->valuedouble;
        parsed.forecast[i].temp_min = d_min->valuedouble;
    }

    parsed.is_offline_cache = 0;

    cJSON_Delete(root);
    *out_data = parsed;
    return 0;
}
