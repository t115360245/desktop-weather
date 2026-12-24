#ifndef JSON_PARSER_H
#define JSON_PARSER_H

/*
 * Parses an Open-Meteo geocoding JSON response and writes the first result's
 * latitude and longitude to *lat and *lon.
 *
 * Returns 0 on success, non-zero on failure.
 */
int parse_geocoding_json(const char *json_str, double *lat, double *lon);

#endif /* JSON_PARSER_H */
