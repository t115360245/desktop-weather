#ifndef STORAGE_IO_H
#define STORAGE_IO_H

#include "weather_types.h"

/*
 * Load favorite city names from a text file (one city per line).
 * Returns the number of loaded cities (>= 0) on success, or -1 on failure.
 */
int storage_load_favorites(const char *path, char cities[][64], int max_count);

/*
 * Load widget configuration from a key=value text file.
 * Returns 0 on success, non-zero on failure.
 */
int storage_load_config(const char *path, WidgetConfig *cfg);

/*
 * Save widget configuration to a key=value text file.
 * Returns 0 on success, non-zero on failure.
 */
int storage_save_config(const char *path, const WidgetConfig *cfg);

/*
 * Save WeatherData as an offline cache file (key=value format).
 * Returns 0 on success, non-zero on failure.
 */
int storage_save_cache(const char *path, const WeatherData *data);

/*
 * Load WeatherData from an offline cache file (key=value format).
 * Sets out_data->is_offline_cache to 1 on success.
 * Returns 0 on success, non-zero on failure.
 */
int storage_load_cache(const char *path, WeatherData *out_data);

#endif /* STORAGE_IO_H */
