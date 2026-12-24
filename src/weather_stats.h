#ifndef WEATHER_STATS_H
#define WEATHER_STATS_H

#include <stddef.h>
#include "weather_types.h"

/*
 * Convert a temperature value from Celsius to Fahrenheit.
 */
double stats_c_to_f(double c);

/*
 * Map a WMO weather interpretation code to a concise English description.
 */
const char* stats_wmo_to_text(int code);

/*
 * Calculate the temperature range (max_t - min_t).
 */
double stats_temp_range(double max_t, double min_t);

/*
 * Generate outfit advice text based on temperature, wind speed, and weather code.
 */
void stats_get_outfit_advice(const WeatherData *data, char *buf, size_t buf_size);

/*
 * Sort an array of WeatherData entries by temperature using pointer-based bubble sort.
 * When ascending is non-zero, sorts from lowest to highest; otherwise highest to lowest.
 */
void stats_sort_by_temp(WeatherData *list, int count, int ascending);

#endif /* WEATHER_STATS_H */
