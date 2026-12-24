#include "weather_stats.h"
#include <stdio.h>

double stats_c_to_f(double c) {
    return (c * 9.0 / 5.0) + 32.0;
}

const char* stats_wmo_to_text(int code) {
    switch (code) {
        case 0:
            return "Clear sky";
        case 1:
            return "Mainly clear";
        case 2:
            return "Partly cloudy";
        case 3:
            return "Overcast";
        case 45:
        case 48:
            return "Fog";
        case 51:
        case 53:
        case 55:
            return "Drizzle";
        case 56:
        case 57:
            return "Freezing drizzle";
        case 61:
        case 63:
        case 65:
            return "Rain";
        case 66:
        case 67:
            return "Freezing rain";
        case 71:
        case 73:
        case 75:
            return "Snowfall";
        case 77:
            return "Snow grains";
        case 80:
        case 81:
        case 82:
            return "Rain showers";
        case 85:
        case 86:
            return "Snow showers";
        case 95:
            return "Thunderstorm";
        case 96:
        case 99:
            return "Thunderstorm with hail";
        default:
            return "Unknown";
    }
}

double stats_temp_range(double max_t, double min_t) {
    return max_t - min_t;
}

static int is_rainy_or_stormy(int code) {
    return (code >= 51 && code <= 67) || (code >= 80 && code <= 82) || (code >= 95 && code <= 99);
}

static int is_snowy(int code) {
    return (code >= 71 && code <= 77) || code == 85 || code == 86;
}

void stats_get_outfit_advice(const WeatherData *data, char *buf, size_t buf_size) {
    const char *base_advice;
    const char *extra_advice = "";

    if (buf == NULL || buf_size == 0) {
        return;
    }

    if (data == NULL) {
        snprintf(buf, buf_size, "No weather data available.");
        return;
    }

    /* Choose base clothing advice using apparent temperature. */
    if (data->apparent_temp >= 30.0) {
        base_advice = "Wear light breathable clothes and stay hydrated.";
    } else if (data->apparent_temp >= 23.0) {
        base_advice = "Short sleeves or light layers are comfortable.";
    } else if (data->apparent_temp >= 16.0) {
        base_advice = "A light jacket or long-sleeve shirt works well.";
    } else if (data->apparent_temp >= 10.0) {
        base_advice = "Wear a sweater or medium jacket.";
    } else {
        base_advice = "Bundle up with a heavy coat and scarf.";
    }

    /* Append precipitation or wind reminders when relevant. */
    if (is_rainy_or_stormy(data->weather_code)) {
        extra_advice = " Bring an umbrella.";
    } else if (is_snowy(data->weather_code)) {
        extra_advice = " Wear waterproof boots.";
    } else if (data->wind_speed >= 30.0) {
        extra_advice = " A windbreaker is recommended.";
    }

    snprintf(buf, buf_size, "%s%s", base_advice, extra_advice);
}

static void swap_weather_data(WeatherData *a, WeatherData *b) {
    WeatherData temp = *a;
    *a = *b;
    *b = temp;
}

void stats_sort_by_temp(WeatherData *list, int count, int ascending) {
    int i;
    int j;

    if (list == NULL || count <= 1) {
        return;
    }

    /* Pointer-based bubble sort comparing adjacent elements. */
    for (i = 0; i < count - 1; i++) {
        int swapped = 0;
        for (j = 0; j < count - 1 - i; j++) {
            WeatherData *left = list + j;
            WeatherData *right = list + j + 1;
            int should_swap = ascending
                ? (left->temperature > right->temperature)
                : (left->temperature < right->temperature);

            if (should_swap) {
                swap_weather_data(left, right);
                swapped = 1;
            }
        }
        if (!swapped) {
            break;
        }
    }
}
