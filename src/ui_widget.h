#ifndef UI_WIDGET_H
#define UI_WIDGET_H

#include <windows.h>
#include "weather_types.h"

/*
 * Render the single-city weather widget card onto the given device context.
 */
void ui_render_weather_widget(HDC hdc, const RECT *rect, const WeatherData *data, const WidgetConfig *cfg);

/*
 * Render the favorite cities temperature ranking list sorted by stats_sort_by_temp().
 * Displays a "no data" message when list is NULL or count <= 0.
 */
void ui_render_city_ranking(HDC hdc, const RECT *rect, const WeatherData *list, int count, const WidgetConfig *cfg);

#endif /* UI_WIDGET_H */
