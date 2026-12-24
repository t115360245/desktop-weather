#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "weather_types.h"

#define WIDGET_CLASS_NAME    L"DesktopWeatherWidgetClass"
#define WIDGET_WINDOW_TITLE  L"Desktop Weather Widget"
#define WIDGET_WIDTH         320
#define WIDGET_HEIGHT        260
#define WIDGET_CORNER_RADIUS 24
#define WIDGET_ALPHA         230
#define REFRESH_TIMER_ID     1
#define REFRESH_INTERVAL_MS  (10 * 60 * 1000)

#define MAX_FAVORITE_CITIES  16
#define IDM_CITY_BASE        1000
#define IDM_VIEW_SINGLE      2001
#define IDM_VIEW_RANK_ASC    2002
#define IDM_VIEW_RANK_DESC   2003
#define IDM_TOGGLE_UNIT      2004
#define IDM_TOGGLE_TOPMOST   2005
#define IDM_REFRESH_NOW      2006
#define IDM_EXIT             2007

static WeatherData g_weather;
static WeatherData g_city_list[MAX_FAVORITE_CITIES];
static char g_favorite_cities[MAX_FAVORITE_CITIES][64];
static int g_favorite_count = 0;
static WidgetConfig g_config;

/* Convert a UTF-8 C string into a wide UTF-16 buffer for Win32 Unicode APIs. */
static void utf8_to_wide(const char *src, wchar_t *dst, int dst_count) {
    if (!dst || dst_count <= 0) {
        return;
    }
    dst[0] = L'\0';
    if (!src || src[0] == '\0') {
        return;
    }
    MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, dst_count);
    dst[dst_count - 1] = L'\0';
}

/* Format current local time into WeatherData.updated_at. */
static void update_timestamp_now(WeatherData *data) {
    SYSTEMTIME st;

    if (!data) {
        return;
    }

    GetLocalTime(&st);
    snprintf(
        data->updated_at,
        sizeof(data->updated_at),
        "%04u-%02u-%02u %02u:%02u:%02u",
        (unsigned)st.wYear,
        (unsigned)st.wMonth,
        (unsigned)st.wDay,
        (unsigned)st.wHour,
        (unsigned)st.wMinute,
        (unsigned)st.wSecond
    );
}

/* Convert Celsius to Fahrenheit when Fahrenheit display mode is enabled. */
static double format_temp_value(double celsius) {
    if (g_config.use_fahrenheit) {
        return celsius * 9.0 / 5.0 + 32.0;
    }
    return celsius;
}

/* Return the active temperature unit suffix. */
static const wchar_t *get_temp_unit_label(void) {
    return g_config.use_fahrenheit ? L"\u00B0F" : L"\u00B0C";
}

/* Helper to fill a single mock city WeatherData record. */
static void fill_mock_city(
    WeatherData *dst,
    const char *city,
    double lat,
    double lon,
    double temp,
    double apparent,
    int humidity,
    double wind,
    int code
) {
    memset(dst, 0, sizeof(*dst));
    strncpy(dst->city, city, sizeof(dst->city) - 1);
    dst->latitude = lat;
    dst->longitude = lon;
    dst->temperature = temp;
    dst->apparent_temp = apparent;
    dst->humidity = humidity;
    dst->wind_speed = wind;
    dst->weather_code = code;
    dst->is_offline_cache = 0;
    update_timestamp_now(dst);

    strncpy(dst->forecast[0].date, "12/24", sizeof(dst->forecast[0].date) - 1);
    dst->forecast[0].temp_max = temp + 2.0;
    dst->forecast[0].temp_min = temp - 4.5;
    dst->forecast[0].weather_code = code;

    strncpy(dst->forecast[1].date, "12/25", sizeof(dst->forecast[1].date) - 1);
    dst->forecast[1].temp_max = temp + 0.5;
    dst->forecast[1].temp_min = temp - 5.5;
    dst->forecast[1].weather_code = 61;

    strncpy(dst->forecast[2].date, "12/26", sizeof(dst->forecast[2].date) - 1);
    dst->forecast[2].temp_max = temp + 1.5;
    dst->forecast[2].temp_min = temp - 4.0;
    dst->forecast[2].weather_code = 1;
}

/* Populate temporary mock weather, favorites, and config data for Phase 2. */
static void init_mock_data(void) {
    memset(&g_config, 0, sizeof(g_config));
    g_config.pos_x = 120;
    g_config.pos_y = 120;
    g_config.use_fahrenheit = 0;
    g_config.always_on_top = 0;
    g_config.view_mode = 0;
    g_config.sort_ascending = 0;
    strncpy(g_config.current_city, "Taipei", sizeof(g_config.current_city) - 1);

    g_favorite_count = 4;
    strncpy(g_favorite_cities[0], "Taipei", sizeof(g_favorite_cities[0]) - 1);
    strncpy(g_favorite_cities[1], "Tokyo", sizeof(g_favorite_cities[1]) - 1);
    strncpy(g_favorite_cities[2], "New York", sizeof(g_favorite_cities[2]) - 1);
    strncpy(g_favorite_cities[3], "London", sizeof(g_favorite_cities[3]) - 1);

    fill_mock_city(&g_city_list[0], "Taipei",   25.0330,  121.5654, 24.5, 25.8, 68, 12.4, 2);
    fill_mock_city(&g_city_list[1], "Tokyo",    35.6762,  139.6503, 14.2, 13.0, 52, 15.1, 1);
    fill_mock_city(&g_city_list[2], "New York", 40.7128,  -74.0060,  6.8,  4.2, 60, 18.6, 3);
    fill_mock_city(&g_city_list[3], "London",   51.5074,   -0.1278, 10.5,  8.9, 78, 16.0, 61);

    g_weather = g_city_list[0];
}

/* Refresh weather data (mock timestamp refresh in Phase 2) and redraw widget. */
static void refresh_weather_data(HWND hwnd) {
    int i;

    for (i = 0; i < g_favorite_count; ++i) {
        update_timestamp_now(&g_city_list[i]);
        if (strcmp(g_city_list[i].city, g_config.current_city) == 0) {
            g_weather = g_city_list[i];
        }
    }
    update_timestamp_now(&g_weather);
    InvalidateRect(hwnd, NULL, FALSE);
}

/* Sync tracked widget position in g_config after window movement. */
static void sync_window_position(HWND hwnd) {
    RECT rc;

    if (GetWindowRect(hwnd, &rc)) {
        g_config.pos_x = rc.left;
        g_config.pos_y = rc.top;
    }
}

/* Apply always-on-top or desktop-level Z-order based on g_config.always_on_top. */
static void apply_window_zorder(HWND hwnd) {
    if (g_config.always_on_top) {
        SetWindowPos(
            hwnd,
            HWND_TOPMOST,
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE
        );
    } else {
        SetWindowPos(
            hwnd,
            HWND_NOTOPMOST,
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE
        );
        SetWindowPos(
            hwnd,
            HWND_BOTTOM,
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE
        );
    }
}

/* Apply a rounded rectangle clip region to the widget window. */
static void apply_rounded_region(HWND hwnd) {
    RECT rc;
    HRGN rgn;

    if (!GetClientRect(hwnd, &rc)) {
        return;
    }

    rgn = CreateRoundRectRgn(
        0,
        0,
        rc.right - rc.left + 1,
        rc.bottom - rc.top + 1,
        WIDGET_CORNER_RADIUS,
        WIDGET_CORNER_RADIUS
    );

    if (rgn != NULL) {
        if (SetWindowRgn(hwnd, rgn, TRUE) == 0) {
            /* Ownership transfers to the system only when SetWindowRgn succeeds. */
            DeleteObject(rgn);
        }
    }
}

/* Simple temporary sort helper for Phase 2 mock ranking preview. */
static void sort_mock_ranking(WeatherData *list, int count, int ascending) {
    int i;
    int j;

    for (i = 0; i < count - 1; ++i) {
        for (j = 0; j < count - 1 - i; ++j) {
            int should_swap = ascending
                ? (list[j].temperature > list[j + 1].temperature)
                : (list[j].temperature < list[j + 1].temperature);
            if (should_swap) {
                WeatherData tmp = list[j];
                list[j] = list[j + 1];
                list[j + 1] = tmp;
            }
        }
    }
}

/* Build and display the right-click popup context menu at the cursor position. */
static void show_context_menu(HWND hwnd) {
    HMENU menu;
    HMENU city_submenu;
    HMENU sort_submenu;
    POINT pt;
    int i;

    menu = CreatePopupMenu();
    if (!menu) {
        return;
    }

    city_submenu = CreatePopupMenu();
    if (city_submenu) {
        for (i = 0; i < g_favorite_count; ++i) {
            wchar_t wcity[64];
            UINT flags = MF_STRING;
            utf8_to_wide(g_favorite_cities[i], wcity, 64);
            if (g_config.view_mode == 0 &&
                strcmp(g_favorite_cities[i], g_config.current_city) == 0) {
                flags |= MF_CHECKED;
            }
            AppendMenuW(city_submenu, flags, (UINT_PTR)(IDM_CITY_BASE + i), wcity);
        }
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)city_submenu, L"切換城市");
    }

    sort_submenu = CreatePopupMenu();
    if (sort_submenu) {
        UINT single_flags = MF_STRING | (g_config.view_mode == 0 ? MF_CHECKED : 0);
        UINT asc_flags = MF_STRING | ((g_config.view_mode == 1 && g_config.sort_ascending) ? MF_CHECKED : 0);
        UINT desc_flags = MF_STRING | ((g_config.view_mode == 1 && !g_config.sort_ascending) ? MF_CHECKED : 0);

        AppendMenuW(sort_submenu, single_flags, IDM_VIEW_SINGLE, L"單城市預報模式");
        AppendMenuW(sort_submenu, asc_flags, IDM_VIEW_RANK_ASC, L"依氣溫由低到高排序");
        AppendMenuW(sort_submenu, desc_flags, IDM_VIEW_RANK_DESC, L"依氣溫由高到低排序");
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)sort_submenu, L"最愛城市依氣溫排序");
    }

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    AppendMenuW(
        menu,
        MF_STRING | (g_config.use_fahrenheit ? MF_CHECKED : 0),
        IDM_TOGGLE_UNIT,
        g_config.use_fahrenheit ? L"切換 °C / °F（目前 °F）" : L"切換 °C / °F（目前 °C）"
    );

    AppendMenuW(
        menu,
        MF_STRING | (g_config.always_on_top ? MF_CHECKED : 0),
        IDM_TOGGLE_TOPMOST,
        g_config.always_on_top ? L"視窗置頂（點此貼齊桌面）" : L"貼齊桌面（點此視窗置頂）"
    );

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, IDM_REFRESH_NOW, L"立即更新");
    AppendMenuW(menu, MF_STRING, IDM_EXIT, L"退出");

    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(
        menu,
        TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN,
        pt.x,
        pt.y,
        0,
        hwnd,
        NULL
    );
    /* Required per Win32 TrackPopupMenu guidance so clicking outside dismisses cleanly. */
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

/* Handle menu commands triggered from the right-click context menu. */
static void handle_menu_command(HWND hwnd, UINT cmd_id) {
    if (cmd_id >= IDM_CITY_BASE && cmd_id < (UINT)(IDM_CITY_BASE + g_favorite_count)) {
        int idx = (int)(cmd_id - IDM_CITY_BASE);
        strncpy(g_config.current_city, g_favorite_cities[idx], sizeof(g_config.current_city) - 1);
        g_config.current_city[sizeof(g_config.current_city) - 1] = '\0';
        g_config.view_mode = 0;
        g_weather = g_city_list[idx];
        refresh_weather_data(hwnd);
        return;
    }

    switch (cmd_id) {
    case IDM_VIEW_SINGLE:
        g_config.view_mode = 0;
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_VIEW_RANK_ASC:
        g_config.view_mode = 1;
        g_config.sort_ascending = 1;
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_VIEW_RANK_DESC:
        g_config.view_mode = 1;
        g_config.sort_ascending = 0;
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_TOGGLE_UNIT:
        g_config.use_fahrenheit = !g_config.use_fahrenheit;
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_TOGGLE_TOPMOST:
        g_config.always_on_top = !g_config.always_on_top;
        apply_window_zorder(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_REFRESH_NOW:
        refresh_weather_data(hwnd);
        break;

    case IDM_EXIT:
        DestroyWindow(hwnd);
        break;

    default:
        break;
    }
}

/* Render placeholder mock weather UI with GDI double buffering. */
static void render_mock_widget(HDC hdc, const RECT *rect) {
    int width = rect->right - rect->left;
    int height = rect->bottom - rect->top;
    HDC mem_dc;
    HBITMAP mem_bmp;
    HBITMAP old_bmp;
    HBRUSH bg_brush;
    HPEN border_pen;
    HPEN old_pen;
    HBRUSH old_brush;
    HFONT font_city;
    HFONT font_temp;
    HFONT font_body;
    HFONT font_small;
    HFONT old_font;
    RECT text_rc;
    wchar_t wcity[64];
    wchar_t wupdated[64];
    wchar_t line[128];
    const wchar_t *unit = get_temp_unit_label();
    int i;

    if (width <= 0 || height <= 0) {
        return;
    }

    mem_dc = CreateCompatibleDC(hdc);
    mem_bmp = CreateCompatibleBitmap(hdc, width, height);
    old_bmp = (HBITMAP)SelectObject(mem_dc, mem_bmp);

    /* Draw dark translucent card background and subtle rounded border. */
    bg_brush = CreateSolidBrush(RGB(24, 30, 44));
    FillRect(mem_dc, rect, bg_brush);

    border_pen = CreatePen(PS_SOLID, 1, RGB(70, 86, 118));
    old_pen = (HPEN)SelectObject(mem_dc, border_pen);
    old_brush = (HBRUSH)SelectObject(mem_dc, GetStockObject(HOLLOW_BRUSH));
    RoundRect(mem_dc, 0, 0, width - 1, height - 1, WIDGET_CORNER_RADIUS, WIDGET_CORNER_RADIUS);

    SetBkMode(mem_dc, TRANSPARENT);

    font_city = CreateFontW(
        22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    font_temp = CreateFontW(
        46, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    font_body = CreateFontW(
        15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    font_small = CreateFontW(
        13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );

    old_font = (HFONT)SelectObject(mem_dc, font_city);

    if (g_config.view_mode == 1) {
        /* Temporary mock favorite-city temperature ranking view. */
        WeatherData sorted[MAX_FAVORITE_CITIES];
        int count = g_favorite_count;

        for (i = 0; i < count; ++i) {
            sorted[i] = g_city_list[i];
        }
        sort_mock_ranking(sorted, count, g_config.sort_ascending);

        SetTextColor(mem_dc, RGB(240, 245, 255));
        SetRect(&text_rc, 20, 16, width - 20, 44);
        DrawTextW(mem_dc, L"Favorite Cities Ranking", -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(mem_dc, font_small);
        SetTextColor(mem_dc, RGB(140, 175, 230));
        SetRect(&text_rc, 20, 44, width - 20, 62);
        DrawTextW(
            mem_dc,
            g_config.sort_ascending ? L"Sort: Low to High" : L"Sort: High to Low",
            -1,
            &text_rc,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE
        );

        SelectObject(mem_dc, font_body);
        SetTextColor(mem_dc, RGB(220, 230, 250));
        for (i = 0; i < count && i < 5; ++i) {
            utf8_to_wide(sorted[i].city, wcity, 64);
            swprintf(
                line,
                128,
                L"%d. %-14s  %.1f%s",
                i + 1,
                wcity,
                format_temp_value(sorted[i].temperature),
                unit
            );
            SetRect(&text_rc, 20, 76 + i * 28, width - 20, 100 + i * 28);
            DrawTextW(mem_dc, line, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    } else {
        /* City title */
        utf8_to_wide(g_weather.city, wcity, 64);
        SetTextColor(mem_dc, RGB(240, 245, 255));
        SetRect(&text_rc, 20, 16, width - 20, 44);
        DrawTextW(mem_dc, wcity, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        /* Status badge */
        SelectObject(mem_dc, font_small);
        SetTextColor(mem_dc, RGB(140, 175, 230));
        SetRect(&text_rc, 20, 18, width - 20, 40);
        DrawTextW(
            mem_dc,
            g_config.always_on_top ? L"PINNED" : L"MOCK PREVIEW",
            -1,
            &text_rc,
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE
        );

        /* Current temperature */
        SelectObject(mem_dc, font_temp);
        SetTextColor(mem_dc, RGB(255, 255, 255));
        swprintf(line, 128, L"%.1f%s", format_temp_value(g_weather.temperature), unit);
        SetRect(&text_rc, 20, 48, width - 20, 102);
        DrawTextW(mem_dc, line, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        /* Apparent temperature, humidity, and wind */
        SelectObject(mem_dc, font_body);
        SetTextColor(mem_dc, RGB(190, 205, 230));
        swprintf(
            line,
            128,
            L"Feels %.1f%s  |  Humidity %d%%  |  Wind %.1f km/h",
            format_temp_value(g_weather.apparent_temp),
            unit,
            g_weather.humidity,
            g_weather.wind_speed
        );
        SetRect(&text_rc, 20, 106, width - 20, 128);
        DrawTextW(mem_dc, line, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        /* 3-day mock forecast rows */
        SetTextColor(mem_dc, RGB(215, 225, 245));
        for (i = 0; i < 3; ++i) {
            wchar_t wdate[32];
            utf8_to_wide(g_weather.forecast[i].date, wdate, 32);
            swprintf(
                line,
                128,
                L"%s    High %.0f%s / Low %.0f%s",
                wdate,
                format_temp_value(g_weather.forecast[i].temp_max),
                unit,
                format_temp_value(g_weather.forecast[i].temp_min),
                unit
            );
            SetRect(&text_rc, 20, 142 + i * 24, width - 20, 164 + i * 24);
            DrawTextW(mem_dc, line, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    }

    /* Footer timestamp */
    SelectObject(mem_dc, font_small);
    SetTextColor(mem_dc, RGB(130, 145, 175));
    utf8_to_wide(g_weather.updated_at, wupdated, 64);
    swprintf(line, 128, L"Updated: %s", wupdated);
    SetRect(&text_rc, 20, height - 30, width - 20, height - 12);
    DrawTextW(mem_dc, line, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    BitBlt(hdc, 0, 0, width, height, mem_dc, 0, 0, SRCCOPY);

    SelectObject(mem_dc, old_font);
    SelectObject(mem_dc, old_pen);
    SelectObject(mem_dc, old_brush);
    SelectObject(mem_dc, old_bmp);

    DeleteObject(font_city);
    DeleteObject(font_temp);
    DeleteObject(font_body);
    DeleteObject(font_small);
    DeleteObject(border_pen);
    DeleteObject(bg_brush);
    DeleteObject(mem_bmp);
    DeleteDC(mem_dc);
}

/* Main window procedure for the desktop weather widget. */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        SetLayeredWindowAttributes(hwnd, 0, WIDGET_ALPHA, LWA_ALPHA);
        apply_rounded_region(hwnd);
        update_timestamp_now(&g_weather);
        SetTimer(hwnd, REFRESH_TIMER_ID, REFRESH_INTERVAL_MS, NULL);
        return 0;

    case WM_NCHITTEST: {
        /* Treat the entire client area as a draggable title bar. */
        LRESULT hit = DefWindowProcW(hwnd, msg, wParam, lParam);
        if (hit == HTCLIENT) {
            return HTCAPTION;
        }
        return hit;
    }

    case WM_NCRBUTTONUP:
        /* Right-clicking a window that returns HTCAPTION triggers WM_NCRBUTTONUP. */
        if (wParam == HTCAPTION) {
            show_context_menu(hwnd);
            return 0;
        }
        break;

    case WM_CONTEXTMENU:
        /* Support keyboard-triggered context menus (Apps key or Shift+F10). */
        if (lParam == (LPARAM)-1) {
            show_context_menu(hwnd);
            return 0;
        }
        break;

    case WM_COMMAND:
        handle_menu_command(hwnd, LOWORD(wParam));
        return 0;

    case WM_EXITSIZEMOVE:
        sync_window_position(hwnd);
        return 0;

    case WM_TIMER:
        if (wParam == REFRESH_TIMER_ID) {
            refresh_weather_data(hwnd);
            return 0;
        }
        break;

    case WM_SIZE:
        apply_rounded_region(hwnd);
        return 0;

    case WM_ERASEBKGND:
        /* Skip background erasure to prevent flicker with double-buffered painting. */
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT rc;
        HDC hdc = BeginPaint(hwnd, &ps);
        GetClientRect(hwnd, &rc);
        render_mock_widget(hdc, &rc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_DESTROY:
        sync_window_position(hwnd);
        KillTimer(hwnd, REFRESH_TIMER_ID);
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

/* Application entry point. */
int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPSTR lpCmdLine,
    int nCmdShow
) {
    WNDCLASSEXW wc;
    DWORD ex_style;
    HWND hwnd;
    MSG msg;

    (void)hPrevInstance;
    (void)lpCmdLine;

    init_mock_data();

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = WIDGET_CLASS_NAME;

    if (!RegisterClassExW(&wc)) {
        return 1;
    }

    ex_style = WS_EX_LAYERED | WS_EX_TOOLWINDOW;
    if (g_config.always_on_top) {
        ex_style |= WS_EX_TOPMOST;
    }

    hwnd = CreateWindowExW(
        ex_style,
        WIDGET_CLASS_NAME,
        WIDGET_WINDOW_TITLE,
        WS_POPUP,
        g_config.pos_x,
        g_config.pos_y,
        WIDGET_WIDTH,
        WIDGET_HEIGHT,
        NULL,
        NULL,
        hInstance,
        NULL
    );

    if (!hwnd) {
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return (int)msg.wParam;
}
