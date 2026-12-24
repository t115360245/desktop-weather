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

static WeatherData g_weather;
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

/* Populate temporary mock weather and config data for Phase 2 development. */
static void init_mock_data(void) {
    memset(&g_config, 0, sizeof(g_config));
    g_config.pos_x = 120;
    g_config.pos_y = 120;
    g_config.use_fahrenheit = 0;
    g_config.always_on_top = 0;
    g_config.view_mode = 0;
    g_config.sort_ascending = 0;
    strncpy(g_config.current_city, "Taipei", sizeof(g_config.current_city) - 1);

    memset(&g_weather, 0, sizeof(g_weather));
    strncpy(g_weather.city, "Taipei", sizeof(g_weather.city) - 1);
    g_weather.latitude = 25.0330;
    g_weather.longitude = 121.5654;
    g_weather.temperature = 24.5;
    g_weather.apparent_temp = 25.8;
    g_weather.humidity = 68;
    g_weather.wind_speed = 12.4;
    g_weather.weather_code = 2;
    g_weather.is_offline_cache = 0;
    strncpy(g_weather.updated_at, "2026-12-24 12:00", sizeof(g_weather.updated_at) - 1);

    strncpy(g_weather.forecast[0].date, "12/24", sizeof(g_weather.forecast[0].date) - 1);
    g_weather.forecast[0].temp_max = 26.0;
    g_weather.forecast[0].temp_min = 19.0;
    g_weather.forecast[0].weather_code = 2;

    strncpy(g_weather.forecast[1].date, "12/25", sizeof(g_weather.forecast[1].date) - 1);
    g_weather.forecast[1].temp_max = 23.0;
    g_weather.forecast[1].temp_min = 17.5;
    g_weather.forecast[1].weather_code = 61;

    strncpy(g_weather.forecast[2].date, "12/26", sizeof(g_weather.forecast[2].date) - 1);
    g_weather.forecast[2].temp_max = 25.0;
    g_weather.forecast[2].temp_min = 18.0;
    g_weather.forecast[2].weather_code = 1;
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

/* Refresh weather data (mock timestamp refresh in Phase 2) and redraw widget. */
static void refresh_weather_data(HWND hwnd) {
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

    /* City title */
    utf8_to_wide(g_weather.city, wcity, 64);
    SetTextColor(mem_dc, RGB(240, 245, 255));
    SetRect(&text_rc, 20, 16, width - 20, 44);
    DrawTextW(mem_dc, wcity, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Mock badge */
    SelectObject(mem_dc, font_small);
    SetTextColor(mem_dc, RGB(140, 175, 230));
    SetRect(&text_rc, 20, 18, width - 20, 40);
    DrawTextW(mem_dc, L"MOCK PREVIEW", -1, &text_rc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    /* Current temperature */
    SelectObject(mem_dc, font_temp);
    SetTextColor(mem_dc, RGB(255, 255, 255));
    swprintf(line, 128, L"%.1f\u00B0C", g_weather.temperature);
    SetRect(&text_rc, 20, 48, width - 20, 102);
    DrawTextW(mem_dc, line, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Apparent temperature, humidity, and wind */
    SelectObject(mem_dc, font_body);
    SetTextColor(mem_dc, RGB(190, 205, 230));
    swprintf(
        line,
        128,
        L"Feels %.1f\u00B0C  |  Humidity %d%%  |  Wind %.1f km/h",
        g_weather.apparent_temp,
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
            L"%s    High %.0f\u00B0C / Low %.0f\u00B0C",
            wdate,
            g_weather.forecast[i].temp_max,
            g_weather.forecast[i].temp_min
        );
        SetRect(&text_rc, 20, 142 + i * 24, width - 20, 164 + i * 24);
        DrawTextW(mem_dc, line, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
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
