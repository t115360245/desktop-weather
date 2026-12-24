#ifndef WEATHER_TYPES_H
#define WEATHER_TYPES_H

/*
 * Shared data structures for Desktop Weather Widget.
 * Convention across modules: return 0 on success, non-zero on failure.
 */

typedef struct ForecastDay {
    char date[16];
    double temp_max;
    double temp_min;
    int weather_code;
} ForecastDay;

typedef struct WeatherData {
    char city[64];
    double latitude;
    double longitude;
    double temperature;
    double apparent_temp;
    int humidity;
    double wind_speed;
    int weather_code;
    ForecastDay forecast[3];
    int is_offline_cache;
    char updated_at[32];
} WeatherData;

typedef struct WidgetConfig {
    int pos_x;
    int pos_y;
    int use_fahrenheit;
    int always_on_top;
    int view_mode;       /* 0 = single-city forecast, 1 = favorite cities temperature ranking */
    int sort_ascending;  /* 1 = low to high, 0 = high to low */
    char current_city[64];
} WidgetConfig;

#endif /* WEATHER_TYPES_H */
