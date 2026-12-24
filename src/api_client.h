#ifndef API_CLIENT_H
#define API_CLIENT_H

/*
 * Performs an HTTP GET request to the given URL.
 * On success, stores a heap-allocated, null-terminated response body in
 * *out_body (caller must free(*out_body)) and the HTTP status code in
 * *out_http_code (if non-NULL).
 *
 * Returns 0 on success, non-zero on failure.
 */
int api_http_get(const char *url, char **out_body, long *out_http_code);

/*
 * Queries the Open-Meteo geocoding API for the given city name and stores
 * the resolved latitude and longitude in *lat and *lon.
 *
 * Returns 0 on success, non-zero on failure.
 */
int api_fetch_city_coords(const char *city, double *lat, double *lon);

#endif /* API_CLIENT_H */
