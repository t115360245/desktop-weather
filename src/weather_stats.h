#ifndef WEATHER_STATS_H
#define WEATHER_STATS_H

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

#endif /* WEATHER_STATS_H */
