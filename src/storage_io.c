#include "storage_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static void trim_line(char *s) {
    size_t len;
    char *start = s;

    if (s == NULL) {
        return;
    }

    len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || isspace((unsigned char)s[len - 1]))) {
        s[--len] = '\0';
    }

    while (*start != '\0' && isspace((unsigned char)*start)) {
        start++;
    }

    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }
}

static void copy_string(char *dst, size_t dst_size, const char *src) {
    if (dst == NULL || dst_size == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}

static int parse_key_value(char *line, char **out_key, char **out_value) {
    char *eq;

    trim_line(line);
    if (line[0] == '\0' || line[0] == '#') {
        return 0;
    }

    eq = strchr(line, '=');
    if (eq == NULL) {
        return 0;
    }

    *eq = '\0';
    *out_key = line;
    *out_value = eq + 1;
    trim_line(*out_key);
    trim_line(*out_value);
    return 1;
}

int storage_load_favorites(const char *path, char cities[][64], int max_count) {
    FILE *fp;
    char line[128];
    int count = 0;

    if (path == NULL || cities == NULL || max_count <= 0) {
        return -1;
    }

    fp = fopen(path, "r");
    if (fp == NULL) {
        return -1;
    }

    while (count < max_count && fgets(line, sizeof(line), fp) != NULL) {
        trim_line(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        copy_string(cities[count], 64, line);
        count++;
    }

    fclose(fp);
    return count;
}

int storage_load_config(const char *path, WidgetConfig *cfg) {
    FILE *fp;
    char line[256];

    if (path == NULL || cfg == NULL) {
        return -1;
    }

    fp = fopen(path, "r");
    if (fp == NULL) {
        return -1;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        char *key = NULL;
        char *val = NULL;

        if (!parse_key_value(line, &key, &val)) {
            continue;
        }

        if (strcmp(key, "pos_x") == 0) {
            cfg->pos_x = atoi(val);
        } else if (strcmp(key, "pos_y") == 0) {
            cfg->pos_y = atoi(val);
        } else if (strcmp(key, "use_fahrenheit") == 0) {
            cfg->use_fahrenheit = atoi(val);
        } else if (strcmp(key, "always_on_top") == 0) {
            cfg->always_on_top = atoi(val);
        } else if (strcmp(key, "view_mode") == 0) {
            cfg->view_mode = atoi(val);
        } else if (strcmp(key, "sort_ascending") == 0) {
            cfg->sort_ascending = atoi(val);
        } else if (strcmp(key, "current_city") == 0) {
            copy_string(cfg->current_city, sizeof(cfg->current_city), val);
        }
    }

    fclose(fp);
    return 0;
}

int storage_save_config(const char *path, const WidgetConfig *cfg) {
    FILE *fp;

    if (path == NULL || cfg == NULL) {
        return -1;
    }

    fp = fopen(path, "w");
    if (fp == NULL) {
        return -1;
    }

    fprintf(fp, "pos_x=%d\n", cfg->pos_x);
    fprintf(fp, "pos_y=%d\n", cfg->pos_y);
    fprintf(fp, "use_fahrenheit=%d\n", cfg->use_fahrenheit);
    fprintf(fp, "always_on_top=%d\n", cfg->always_on_top);
    fprintf(fp, "view_mode=%d\n", cfg->view_mode);
    fprintf(fp, "sort_ascending=%d\n", cfg->sort_ascending);
    fprintf(fp, "current_city=%s\n", cfg->current_city);

    if (fclose(fp) != 0) {
        return -1;
    }
    return 0;
}

int storage_save_cache(const char *path, const WeatherData *data) {
    FILE *fp;
    int i;

    if (path == NULL || data == NULL) {
        return -1;
    }

    fp = fopen(path, "w");
    if (fp == NULL) {
        return -1;
    }

    fprintf(fp, "city=%s\n", data->city);
    fprintf(fp, "latitude=%.6f\n", data->latitude);
    fprintf(fp, "longitude=%.6f\n", data->longitude);
    fprintf(fp, "temperature=%.2f\n", data->temperature);
    fprintf(fp, "apparent_temp=%.2f\n", data->apparent_temp);
    fprintf(fp, "humidity=%d\n", data->humidity);
    fprintf(fp, "wind_speed=%.2f\n", data->wind_speed);
    fprintf(fp, "weather_code=%d\n", data->weather_code);
    fprintf(fp, "is_offline_cache=%d\n", data->is_offline_cache);
    fprintf(fp, "updated_at=%s\n", data->updated_at);

    for (i = 0; i < 3; i++) {
        fprintf(fp, "forecast%d_date=%s\n", i, data->forecast[i].date);
        fprintf(fp, "forecast%d_temp_max=%.2f\n", i, data->forecast[i].temp_max);
        fprintf(fp, "forecast%d_temp_min=%.2f\n", i, data->forecast[i].temp_min);
        fprintf(fp, "forecast%d_weather_code=%d\n", i, data->forecast[i].weather_code);
    }

    if (fclose(fp) != 0) {
        return -1;
    }
    return 0;
}

int storage_load_cache(const char *path, WeatherData *out_data) {
    FILE *fp;
    char line[256];
    int has_city = 0;

    if (path == NULL || out_data == NULL) {
        return -1;
    }

    fp = fopen(path, "r");
    if (fp == NULL) {
        return -1;
    }

    memset(out_data, 0, sizeof(*out_data));

    while (fgets(line, sizeof(line), fp) != NULL) {
        char *key = NULL;
        char *val = NULL;

        if (!parse_key_value(line, &key, &val)) {
            continue;
        }

        if (strcmp(key, "city") == 0) {
            copy_string(out_data->city, sizeof(out_data->city), val);
            has_city = 1;
        } else if (strcmp(key, "latitude") == 0) {
            out_data->latitude = atof(val);
        } else if (strcmp(key, "longitude") == 0) {
            out_data->longitude = atof(val);
        } else if (strcmp(key, "temperature") == 0) {
            out_data->temperature = atof(val);
        } else if (strcmp(key, "apparent_temp") == 0) {
            out_data->apparent_temp = atof(val);
        } else if (strcmp(key, "humidity") == 0) {
            out_data->humidity = atoi(val);
        } else if (strcmp(key, "wind_speed") == 0) {
            out_data->wind_speed = atof(val);
        } else if (strcmp(key, "weather_code") == 0) {
            out_data->weather_code = atoi(val);
        } else if (strcmp(key, "updated_at") == 0) {
            copy_string(out_data->updated_at, sizeof(out_data->updated_at), val);
        } else if (strncmp(key, "forecast", 8) == 0 && key[8] >= '0' && key[8] <= '2' && key[9] == '_') {
            int idx = key[8] - '0';
            const char *field = key + 10;

            if (strcmp(field, "date") == 0) {
                copy_string(out_data->forecast[idx].date, sizeof(out_data->forecast[idx].date), val);
            } else if (strcmp(field, "temp_max") == 0) {
                out_data->forecast[idx].temp_max = atof(val);
            } else if (strcmp(field, "temp_min") == 0) {
                out_data->forecast[idx].temp_min = atof(val);
            } else if (strcmp(field, "weather_code") == 0) {
                out_data->forecast[idx].weather_code = atoi(val);
            }
        }
    }

    fclose(fp);

    if (!has_city || out_data->city[0] == '\0') {
        return -1;
    }

    out_data->is_offline_cache = 1;
    return 0;
}
