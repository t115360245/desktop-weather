#ifndef JSON_PARSER_H
#define JSON_PARSER_H

#include "weather_types.h"

/*
 * Parses an Open-Meteo geocoding JSON response and writes the first result's
 * latitude and longitude to *lat and *lon.
 *
 * Returns 0 on success, non-zero on failure.
 */
int parse_geocoding_json(const char *json_str, double *lat, double *lon);

/*
 * Parses an Open-Meteo forecast JSON response (current conditions and 3-day
 * daily forecast) into *out_data, setting is_offline_cache to 0.
 *
 * Returns 0 on success, non-zero on failure.
 */
int parse_forecast_json(const char *json_str, WeatherData *out_data);

#endif /* JSON_PARSER_H */
