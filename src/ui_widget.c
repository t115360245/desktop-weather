#include "ui_widget.h"
#include "weather_stats.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_RANKING_ITEMS 64

typedef struct ThemeColors {
    COLORREF bg_top;
    COLORREF bg_card;
    COLORREF accent;
    COLORREF text_primary;
    COLORREF text_secondary;
    COLORREF border;
    COLORREF badge_bg;
    COLORREF badge_text;
} ThemeColors;

/*
 * Convert a UTF-8 C string to a UTF-16 wide string for Win32 Unicode GDI APIs.
 */
static void utf8_to_wide(const char *src, wchar_t *dst, int dst_chars) {
    if (dst == NULL || dst_chars <= 0) {
        return;
    }
    dst[0] = L'\0';
    if (src == NULL || src[0] == '\0') {
        return;
    }
    MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, dst_chars);
    dst[dst_chars - 1] = L'\0';
}

static ThemeColors get_theme_by_temp(double temp_c) {
    ThemeColors theme;

    theme.badge_bg = RGB(214, 146, 48);
    theme.badge_text = RGB(24, 18, 10);

    if (temp_c <= 10.0) {
        /* Cold blue theme */
        theme.bg_top = RGB(22, 42, 74);
        theme.bg_card = RGB(34, 59, 98);
        theme.accent = RGB(120, 195, 255);
        theme.text_primary = RGB(240, 248, 255);
        theme.text_secondary = RGB(180, 208, 238);
        theme.border = RGB(74, 118, 168);
    } else if (temp_c <= 20.0) {
        /* Cool teal theme */
        theme.bg_top = RGB(24, 58, 72);
        theme.bg_card = RGB(35, 78, 94);
        theme.accent = RGB(118, 224, 212);
        theme.text_primary = RGB(238, 250, 250);
        theme.text_secondary = RGB(178, 218, 220);
        theme.border = RGB(76, 134, 148);
    } else if (temp_c <= 28.0) {
        /* Mild sky theme */
        theme.bg_top = RGB(34, 72, 110);
        theme.bg_card = RGB(48, 92, 136);
        theme.accent = RGB(255, 214, 112);
        theme.text_primary = RGB(248, 251, 255);
        theme.text_secondary = RGB(196, 216, 236);
        theme.border = RGB(96, 142, 184);
    } else {
        /* Warm amber theme */
        theme.bg_top = RGB(98, 44, 30);
        theme.bg_card = RGB(122, 60, 40);
        theme.accent = RGB(255, 192, 92);
        theme.text_primary = RGB(255, 246, 238);
        theme.text_secondary = RGB(240, 204, 182);
        theme.border = RGB(168, 98, 72);
    }

    return theme;
}

static HFONT create_ui_font(int height, int weight) {
    return CreateFontW(
        height, 0, 0, 0, weight,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI"
    );
}

static void fill_solid_rect(HDC hdc, const RECT *r, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(hdc, r, brush);
    DeleteObject(brush);
}

static void draw_rounded_card(HDC hdc, const RECT *r, int radius, COLORREF fill, COLORREF border) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ old_brush = SelectObject(hdc, brush);
    HGDIOBJ old_pen = SelectObject(hdc, pen);

    RoundRect(hdc, r->left, r->top, r->right, r->bottom, radius, radius);

    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
}

static double convert_temp(double temp_c, const WidgetConfig *cfg) {
    if (cfg != NULL && cfg->use_fahrenheit) {
        return stats_c_to_f(temp_c);
    }
    return temp_c;
}

static const wchar_t *temp_unit_symbol(const WidgetConfig *cfg) {
    if (cfg != NULL && cfg->use_fahrenheit) {
        return L"\u00B0F";
    }
    return L"\u00B0C";
}

static void render_weather_widget_impl(HDC hdc, const RECT *rect, const WeatherData *data, const WidgetConfig *cfg) {
    ThemeColors theme;
    HFONT font_city;
    HFONT font_temp;
    HFONT font_body;
    HFONT font_small;
    HFONT font_badge;
    HGDIOBJ old_font;
    RECT area;
    int width;
    int pad = 16;
    int city_right;

    width = rect->right - rect->left;
    if (width <= 0 || rect->bottom - rect->top <= 0) {
        return;
    }

    theme = get_theme_by_temp(data != NULL ? data->temperature : 22.0);
    fill_solid_rect(hdc, rect, theme.bg_top);
    SetBkMode(hdc, TRANSPARENT);

    font_city = create_ui_font(-22, FW_BOLD);
    font_temp = create_ui_font(-48, FW_BOLD);
    font_body = create_ui_font(-14, FW_NORMAL);
    font_small = create_ui_font(-12, FW_NORMAL);
    font_badge = create_ui_font(-11, FW_BOLD);
    old_font = SelectObject(hdc, font_body);

    if (data == NULL) {
        RECT msg_rect = *rect;
        SetTextColor(hdc, theme.text_primary);
        SelectObject(hdc, font_city);
        DrawTextW(hdc, L"\u7121\u8CC7\u6599", -1, &msg_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        goto cleanup;
    }

    /* Reserve top-right space when showing the Offline Cache badge. */
    city_right = rect->right - pad;
    if (data->is_offline_cache) {
        RECT badge_rect;
        SetRect(&badge_rect, rect->right - pad - 92, rect->top + pad + 4, rect->right - pad, rect->top + pad + 26);
        draw_rounded_card(hdc, &badge_rect, 10, theme.badge_bg, theme.badge_bg);
        SetTextColor(hdc, theme.badge_text);
        SelectObject(hdc, font_badge);
        DrawTextW(hdc, L"Offline Cache", -1, &badge_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        city_right = badge_rect.left - 8;
    }

    /* City name header */
    {
        wchar_t city_w[128];
        utf8_to_wide(data->city[0] != '\0' ? data->city : "Unknown", city_w, 128);
        SetRect(&area, rect->left + pad, rect->top + pad, city_right, rect->top + pad + 30);
        SetTextColor(hdc, theme.text_primary);
        SelectObject(hdc, font_city);
        DrawTextW(hdc, city_w, -1, &area, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    /* Large temperature display */
    {
        wchar_t temp_w[64];
        double display_temp = convert_temp(data->temperature, cfg);
        swprintf(temp_w, 64, L"%.1f%s", display_temp, temp_unit_symbol(cfg));
        SetRect(&area, rect->left + pad, rect->top + pad + 32, rect->right - pad, rect->top + pad + 90);
        SetTextColor(hdc, theme.accent);
        SelectObject(hdc, font_temp);
        DrawTextW(hdc, temp_w, -1, &area, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    /* Weather condition and metrics */
    {
        const char *cond = stats_wmo_to_text(data->weather_code);
        wchar_t cond_w[64];
        wchar_t meta_w[160];
        double feels = convert_temp(data->apparent_temp, cfg);

        utf8_to_wide(cond, cond_w, 64);
        swprintf(
            meta_w,
            160,
            L"%s   |   Feels %.1f%s   |   Humidity %d%%   |   Wind %.1f km/h",
            cond_w,
            feels,
            temp_unit_symbol(cfg),
            data->humidity,
            data->wind_speed
        );

        SetRect(&area, rect->left + pad, rect->top + pad + 94, rect->right - pad, rect->top + pad + 116);
        SetTextColor(hdc, theme.text_secondary);
        SelectObject(hdc, font_small);
        DrawTextW(hdc, meta_w, -1, &area, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    /* Outfit advice card */
    {
        char advice_utf8[256];
        wchar_t advice_w[256];
        RECT card_rect;

        stats_get_outfit_advice(data, advice_utf8, sizeof(advice_utf8));
        utf8_to_wide(advice_utf8, advice_w, 256);

        SetRect(&card_rect, rect->left + pad, rect->top + pad + 126, rect->right - pad, rect->top + pad + 178);
        draw_rounded_card(hdc, &card_rect, 10, theme.bg_card, theme.border);

        SetRect(&area, card_rect.left + 10, card_rect.top + 6, card_rect.right - 10, card_rect.bottom - 6);
        SetTextColor(hdc, theme.text_primary);
        SelectObject(hdc, font_body);
        DrawTextW(hdc, advice_w, -1, &area, DT_LEFT | DT_VCENTER | DT_WORDBREAK);
    }

    /* 3-day forecast cards */
    {
        int i;
        int gap = 8;
        int card_top = rect->top + pad + 190;
        int card_bottom = rect->bottom - pad - 20;
        int avail_w = width - pad * 2 - gap * 2;
        int card_w = avail_w / 3;

        if (card_bottom < card_top + 60) {
            card_bottom = card_top + 60;
        }

        for (i = 0; i < 3; i++) {
            RECT fcard;
            RECT line_rect;
            wchar_t date_w[32];
            wchar_t desc_w[64];
            wchar_t range_w[64];
            double tmax = convert_temp(data->forecast[i].temp_max, cfg);
            double tmin = convert_temp(data->forecast[i].temp_min, cfg);
            double diff = stats_temp_range(tmax, tmin);
            int left = rect->left + pad + i * (card_w + gap);

            SetRect(&fcard, left, card_top, left + card_w, card_bottom);
            draw_rounded_card(hdc, &fcard, 8, theme.bg_card, theme.border);

            utf8_to_wide(data->forecast[i].date[0] != '\0' ? data->forecast[i].date : "--", date_w, 32);
            utf8_to_wide(stats_wmo_to_text(data->forecast[i].weather_code), desc_w, 64);
            swprintf(range_w, 64, L"%.0f%s / %.0f%s (\u0394%.0f)", tmax, L"\u00B0", tmin, L"\u00B0", diff);

            SetTextColor(hdc, theme.text_secondary);
            SelectObject(hdc, font_small);
            SetRect(&line_rect, fcard.left + 6, fcard.top + 8, fcard.right - 6, fcard.top + 26);
            DrawTextW(hdc, date_w, -1, &line_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            SetTextColor(hdc, theme.text_primary);
            SelectObject(hdc, font_small);
            SetRect(&line_rect, fcard.left + 6, fcard.top + 28, fcard.right - 6, fcard.top + 48);
            DrawTextW(hdc, desc_w, -1, &line_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            SetTextColor(hdc, theme.accent);
            SelectObject(hdc, font_body);
            SetRect(&line_rect, fcard.left + 4, fcard.top + 50, fcard.right - 4, fcard.bottom - 8);
            DrawTextW(hdc, range_w, -1, &line_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    /* Footer timestamp */
    if (data->updated_at[0] != '\0') {
        wchar_t time_w[64];
        wchar_t footer_w[96];
        utf8_to_wide(data->updated_at, time_w, 64);
        swprintf(footer_w, 96, L"Updated: %s", time_w);

        SetRect(&area, rect->left + pad, rect->bottom - 24, rect->right - pad, rect->bottom - 6);
        SetTextColor(hdc, theme.text_secondary);
        SelectObject(hdc, font_small);
        DrawTextW(hdc, footer_w, -1, &area, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

cleanup:
    SelectObject(hdc, old_font);
    DeleteObject(font_city);
    DeleteObject(font_temp);
    DeleteObject(font_body);
    DeleteObject(font_small);
    DeleteObject(font_badge);
}

static void render_city_ranking_impl(HDC hdc, const RECT *rect, const WeatherData *list, int count, const WidgetConfig *cfg) {
    ThemeColors theme;
    HFONT font_title;
    HFONT font_row;
    HFONT font_small;
    HGDIOBJ old_font;
    WeatherData sorted[MAX_RANKING_ITEMS];
    int safe_count;
    int ascending;
    int pad = 16;
    int i;
    int row_top;
    int row_height = 38;
    int row_gap = 6;
    RECT area;

    if (rect->right - rect->left <= 0 || rect->bottom - rect->top <= 0) {
        return;
    }

    theme = get_theme_by_temp(22.0);
    fill_solid_rect(hdc, rect, theme.bg_top);
    SetBkMode(hdc, TRANSPARENT);

    font_title = create_ui_font(-20, FW_BOLD);
    font_row = create_ui_font(-15, FW_SEMIBOLD);
    font_small = create_ui_font(-12, FW_NORMAL);
    old_font = SelectObject(hdc, font_row);

    ascending = (cfg != NULL) ? cfg->sort_ascending : 0;

    /* Title bar */
    {
        const wchar_t *order_text = ascending ? L"Low to High" : L"High to Low";
        wchar_t title_w[96];
        swprintf(title_w, 96, L"City Temperature Ranking (%s)", order_text);
        SetRect(&area, rect->left + pad, rect->top + pad, rect->right - pad, rect->top + pad + 28);
        SetTextColor(hdc, theme.text_primary);
        SelectObject(hdc, font_title);
        DrawTextW(hdc, title_w, -1, &area, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    if (list == NULL || count <= 0) {
        SetRect(&area, rect->left + pad, rect->top + pad + 40, rect->right - pad, rect->bottom - pad);
        SetTextColor(hdc, theme.text_secondary);
        SelectObject(hdc, font_title);
        DrawTextW(hdc, L"\u7121\u8CC7\u6599", -1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        goto cleanup;
    }

    safe_count = count;
    if (safe_count > MAX_RANKING_ITEMS) {
        safe_count = MAX_RANKING_ITEMS;
    }

    memcpy(sorted, list, (size_t)safe_count * sizeof(WeatherData));
    stats_sort_by_temp(sorted, safe_count, ascending);

    row_top = rect->top + pad + 40;
    for (i = 0; i < safe_count; i++) {
        RECT row_rect;
        RECT col_rank;
        RECT col_city;
        RECT col_cond;
        RECT col_temp;
        wchar_t rank_w[16];
        wchar_t city_w[128];
        wchar_t cond_w[64];
        wchar_t temp_w[32];
        double display_temp;

        if (row_top + row_height > rect->bottom - pad) {
            break;
        }

        SetRect(&row_rect, rect->left + pad, row_top, rect->right - pad, row_top + row_height);
        draw_rounded_card(hdc, &row_rect, 8, theme.bg_card, theme.border);

        swprintf(rank_w, 16, L"#%d", i + 1);
        utf8_to_wide(sorted[i].city[0] != '\0' ? sorted[i].city : "Unknown", city_w, 128);
        utf8_to_wide(stats_wmo_to_text(sorted[i].weather_code), cond_w, 64);
        display_temp = convert_temp(sorted[i].temperature, cfg);
        swprintf(temp_w, 32, L"%.1f%s", display_temp, temp_unit_symbol(cfg));

        SetRect(&col_rank, row_rect.left + 10, row_rect.top, row_rect.left + 46, row_rect.bottom);
        SetRect(&col_city, row_rect.left + 46, row_rect.top, row_rect.right - 170, row_rect.bottom);
        SetRect(&col_cond, row_rect.right - 170, row_rect.top, row_rect.right - 78, row_rect.bottom);
        SetRect(&col_temp, row_rect.right - 78, row_rect.top, row_rect.right - 10, row_rect.bottom);

        SetTextColor(hdc, theme.accent);
        SelectObject(hdc, font_row);
        DrawTextW(hdc, rank_w, -1, &col_rank, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SetTextColor(hdc, theme.text_primary);
        SelectObject(hdc, font_row);
        DrawTextW(hdc, city_w, -1, &col_city, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        SetTextColor(hdc, theme.text_secondary);
        SelectObject(hdc, font_small);
        DrawTextW(hdc, cond_w, -1, &col_cond, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        SetTextColor(hdc, theme.accent);
        SelectObject(hdc, font_row);
        DrawTextW(hdc, temp_w, -1, &col_temp, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

        row_top += row_height + row_gap;
    }

cleanup:
    SelectObject(hdc, old_font);
    DeleteObject(font_title);
    DeleteObject(font_row);
    DeleteObject(font_small);
}

void ui_render_weather_widget(HDC hdc, const RECT *rect, const WeatherData *data, const WidgetConfig *cfg) {
    int width;
    int height;
    HDC mem_dc;
    HBITMAP mem_bmp;
    HGDIOBJ old_bmp;
    RECT local_rect;

    if (hdc == NULL || rect == NULL) {
        return;
    }

    width = rect->right - rect->left;
    height = rect->bottom - rect->top;
    if (width <= 0 || height <= 0) {
        return;
    }

    /* Double-buffer onto an off-screen memory DC to eliminate flicker. */
    mem_dc = CreateCompatibleDC(hdc);
    mem_bmp = CreateCompatibleBitmap(hdc, width, height);
    if (mem_dc == NULL || mem_bmp == NULL) {
        if (mem_bmp != NULL) {
            DeleteObject(mem_bmp);
        }
        if (mem_dc != NULL) {
            DeleteDC(mem_dc);
        }
        render_weather_widget_impl(hdc, rect, data, cfg);
        return;
    }

    old_bmp = SelectObject(mem_dc, mem_bmp);
    SetRect(&local_rect, 0, 0, width, height);
    render_weather_widget_impl(mem_dc, &local_rect, data, cfg);
    BitBlt(hdc, rect->left, rect->top, width, height, mem_dc, 0, 0, SRCCOPY);

    SelectObject(mem_dc, old_bmp);
    DeleteObject(mem_bmp);
    DeleteDC(mem_dc);
}

void ui_render_city_ranking(HDC hdc, const RECT *rect, const WeatherData *list, int count, const WidgetConfig *cfg) {
    int width;
    int height;
    HDC mem_dc;
    HBITMAP mem_bmp;
    HGDIOBJ old_bmp;
    RECT local_rect;

    if (hdc == NULL || rect == NULL) {
        return;
    }

    width = rect->right - rect->left;
    height = rect->bottom - rect->top;
    if (width <= 0 || height <= 0) {
        return;
    }

    /* Double-buffer onto an off-screen memory DC to eliminate flicker. */
    mem_dc = CreateCompatibleDC(hdc);
    mem_bmp = CreateCompatibleBitmap(hdc, width, height);
    if (mem_dc == NULL || mem_bmp == NULL) {
        if (mem_bmp != NULL) {
            DeleteObject(mem_bmp);
        }
        if (mem_dc != NULL) {
            DeleteDC(mem_dc);
        }
        render_city_ranking_impl(hdc, rect, list, count, cfg);
        return;
    }

    old_bmp = SelectObject(mem_dc, mem_bmp);
    SetRect(&local_rect, 0, 0, width, height);
    render_city_ranking_impl(mem_dc, &local_rect, list, count, cfg);
    BitBlt(hdc, rect->left, rect->top, width, height, mem_dc, 0, 0, SRCCOPY);

    SelectObject(mem_dc, old_bmp);
    DeleteObject(mem_bmp);
    DeleteDC(mem_dc);
}
