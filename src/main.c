#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "weather_types.h"
#include "api_client.h"
#include "json_parser.h"
#include "weather_stats.h"
#include "storage_io.h"
#include "ui_widget.h"

#define WIDGET_CLASS_NAME        L"DesktopWeatherWidgetClass"
#define WIDGET_WINDOW_TITLE      L"Desktop Weather Widget"
#define WIDGET_WIDTH             400
#define WIDGET_HEIGHT            330
#define WIDGET_CORNER_RADIUS     24
#define WIDGET_ALPHA             235

#define REFRESH_TIMER_ID         1
#define REFRESH_INTERVAL_MS      (10 * 60 * 1000)
#define WM_APP_INITIAL_REFRESH   (WM_APP + 1)

#define MAX_FAVORITE_CITIES      16
#define IDM_CITY_BASE            1000
#define IDM_VIEW_SINGLE          2001
#define IDM_VIEW_RANK_ASC        2002
#define IDM_VIEW_RANK_DESC       2003
#define IDM_TOGGLE_UNIT          2004
#define IDM_TOGGLE_TOPMOST       2005
#define IDM_REFRESH_NOW          2006
#define IDM_EXIT                 2007

static WeatherData g_weather;
static int g_has_weather = 0;

static WeatherData g_city_list[MAX_FAVORITE_CITIES];
static int g_ranking_count = 0;

static char g_favorite_cities[MAX_FAVORITE_CITIES][64];
static int g_favorite_count = 0;

static WidgetConfig g_config;

static char g_data_dir[MAX_PATH] = "data";
static char g_favorites_path[MAX_PATH] = "data\\favorites.txt";
static char g_config_path[MAX_PATH] = "data\\config.txt";
static char g_cache_path[MAX_PATH] = "data\\cache.txt";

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

/* Check whether a file path exists on disk. */
static int file_exists_a(const char *path) {
    DWORD attrs = GetFileAttributesA(path);
    return (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY));
}

/* Locate the project data directory from CWD or relative to the executable. */
static void init_data_paths(void) {
    char exe_path[MAX_PATH];
    char candidate_dir[MAX_PATH];
    char candidate_fav[MAX_PATH];
    const char *rel_dirs[3] = { "data", "..\\data", "..\\..\\data" };
    int i;

    if (file_exists_a("data\\favorites.txt")) {
        snprintf(g_data_dir, sizeof(g_data_dir), "data");
    } else if (GetModuleFileNameA(NULL, exe_path, MAX_PATH) > 0) {
        char *slash = strrchr(exe_path, '\\');
        if (slash != NULL) {
            *slash = '\0';
        }

        snprintf(g_data_dir, sizeof(g_data_dir), "%s\\data", exe_path);
        for (i = 0; i < 3; ++i) {
            snprintf(candidate_dir, sizeof(candidate_dir), "%s\\%s", exe_path, rel_dirs[i]);
            snprintf(candidate_fav, sizeof(candidate_fav), "%s\\favorites.txt", candidate_dir);
            if (file_exists_a(candidate_fav)) {
                snprintf(g_data_dir, sizeof(g_data_dir), "%s", candidate_dir);
                break;
            }
        }
    }

    snprintf(g_favorites_path, sizeof(g_favorites_path), "%s\\favorites.txt", g_data_dir);
    snprintf(g_config_path, sizeof(g_config_path), "%s\\config.txt", g_data_dir);
    snprintf(g_cache_path, sizeof(g_cache_path), "%s\\cache.txt", g_data_dir);
}

/* Ensure the data directory exists before writing config or cache files. */
static void ensure_data_dir_exists(void) {
    CreateDirectoryA(g_data_dir, NULL);
}

/* Save current widget configuration to disk. */
static void save_widget_config(void) {
    ensure_data_dir_exists();
    storage_save_config(g_config_path, &g_config);
}

/* Load saved configuration and favorite cities, falling back to safe defaults. */
static void load_initial_state(void) {
    int loaded_favorites;

    memset(&g_config, 0, sizeof(g_config));
    g_config.pos_x = 120;
    g_config.pos_y = 120;
    g_config.use_fahrenheit = 0;
    g_config.always_on_top = 0;
    g_config.view_mode = 0;
    g_config.sort_ascending = 0;
    snprintf(g_config.current_city, sizeof(g_config.current_city), "Taipei");

    storage_load_config(g_config_path, &g_config);

    /* Guard against completely off-screen saved positions. */
    if (g_config.pos_x < GetSystemMetrics(SM_XVIRTUALSCREEN) - WIDGET_WIDTH + 40 ||
        g_config.pos_y < GetSystemMetrics(SM_YVIRTUALSCREEN) - WIDGET_HEIGHT + 40) {
        g_config.pos_x = 120;
        g_config.pos_y = 120;
    }

    loaded_favorites = storage_load_favorites(
        g_favorites_path,
        g_favorite_cities,
        MAX_FAVORITE_CITIES
    );
    if (loaded_favorites > 0) {
        g_favorite_count = loaded_favorites;
    } else {
        g_favorite_count = 1;
        snprintf(g_favorite_cities[0], sizeof(g_favorite_cities[0]), "Taipei");
    }

    if (g_config.current_city[0] == '\0') {
        snprintf(g_config.current_city, sizeof(g_config.current_city), "%s", g_favorite_cities[0]);
    }

    memset(&g_weather, 0, sizeof(g_weather));
    g_has_weather = (storage_load_cache(g_cache_path, &g_weather) == 0);
}

/*
 * Fetch weather for all favorite cities to build the ranking list and update
 * the active city. If the first request fails (e.g. offline), stop subsequent
 * requests immediately, clear the ranking count to 0, and load offline cache.
 */
static void refresh_all_weather(HWND hwnd) {
    int i;
    int found_current = 0;
    WeatherData fetched;

    g_ranking_count = 0;

    for (i = 0; i < g_favorite_count; ++i) {
        memset(&fetched, 0, sizeof(fetched));
        if (api_fetch_weather(g_favorite_cities[i], &fetched) != 0) {
            if (i == 0) {
                g_ranking_count = 0;
                if (storage_load_cache(g_cache_path, &g_weather) == 0) {
                    g_has_weather = 1;
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return;
            }
            continue;
        }

        g_city_list[g_ranking_count++] = fetched;
        if (strcmp(fetched.city, g_config.current_city) == 0) {
            g_weather = fetched;
            g_has_weather = 1;
            found_current = 1;
        }
    }

    if (g_ranking_count > 0) {
        stats_sort_by_temp(g_city_list, g_ranking_count, g_config.sort_ascending);
    }

    if (!found_current) {
        memset(&fetched, 0, sizeof(fetched));
        if (g_config.current_city[0] != '\0' &&
            api_fetch_weather(g_config.current_city, &fetched) == 0) {
            g_weather = fetched;
            g_has_weather = 1;
            found_current = 1;
        } else if (g_ranking_count > 0) {
            g_weather = g_city_list[0];
            g_has_weather = 1;
            found_current = 1;
        } else if (storage_load_cache(g_cache_path, &g_weather) == 0) {
            g_has_weather = 1;
        }
    }

    if (found_current && g_has_weather && g_weather.is_offline_cache == 0) {
        ensure_data_dir_exists();
        storage_save_cache(g_cache_path, &g_weather);
    }

    InvalidateRect(hwnd, NULL, FALSE);
}

/* Switch active city using cached ranking entry if available, or fetch live. */
static void select_active_city(HWND hwnd, const char *city_name) {
    int i;
    WeatherData fetched;

    if (!city_name || city_name[0] == '\0') {
        return;
    }

    snprintf(g_config.current_city, sizeof(g_config.current_city), "%s", city_name);
    g_config.view_mode = 0;

    for (i = 0; i < g_ranking_count; ++i) {
        if (strcmp(g_city_list[i].city, city_name) == 0) {
            g_weather = g_city_list[i];
            g_has_weather = 1;
            ensure_data_dir_exists();
            storage_save_cache(g_cache_path, &g_weather);
            save_widget_config();
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
    }

    memset(&fetched, 0, sizeof(fetched));
    if (api_fetch_weather(city_name, &fetched) == 0) {
        g_weather = fetched;
        g_has_weather = 1;
        ensure_data_dir_exists();
        storage_save_cache(g_cache_path, &g_weather);
    } else {
        g_ranking_count = 0;
        if (storage_load_cache(g_cache_path, &g_weather) == 0) {
            g_has_weather = 1;
        }
    }

    save_widget_config();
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
        select_active_city(hwnd, g_favorite_cities[idx]);
        return;
    }

    switch (cmd_id) {
    case IDM_VIEW_SINGLE:
        g_config.view_mode = 0;
        save_widget_config();
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_VIEW_RANK_ASC:
        g_config.view_mode = 1;
        g_config.sort_ascending = 1;
        if (g_ranking_count > 0) {
            stats_sort_by_temp(g_city_list, g_ranking_count, g_config.sort_ascending);
        }
        save_widget_config();
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_VIEW_RANK_DESC:
        g_config.view_mode = 1;
        g_config.sort_ascending = 0;
        if (g_ranking_count > 0) {
            stats_sort_by_temp(g_city_list, g_ranking_count, g_config.sort_ascending);
        }
        save_widget_config();
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_TOGGLE_UNIT:
        g_config.use_fahrenheit = !g_config.use_fahrenheit;
        save_widget_config();
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_TOGGLE_TOPMOST:
        g_config.always_on_top = !g_config.always_on_top;
        apply_window_zorder(hwnd);
        save_widget_config();
        InvalidateRect(hwnd, NULL, FALSE);
        break;

    case IDM_REFRESH_NOW:
        refresh_all_weather(hwnd);
        break;

    case IDM_EXIT:
        DestroyWindow(hwnd);
        break;

    default:
        break;
    }
}

/* Render the active view via ui_widget with offscreen double buffering. */
static void paint_widget(HWND hwnd, HDC hdc) {
    RECT rc;
    int width;
    int height;
    HDC mem_dc;
    HBITMAP mem_bmp;
    HBITMAP old_bmp;

    if (!GetClientRect(hwnd, &rc)) {
        return;
    }

    width = rc.right - rc.left;
    height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) {
        return;
    }

    mem_dc = CreateCompatibleDC(hdc);
    mem_bmp = CreateCompatibleBitmap(hdc, width, height);
    old_bmp = (HBITMAP)SelectObject(mem_dc, mem_bmp);

    if (g_config.view_mode == 1) {
        ui_render_city_ranking(mem_dc, &rc, g_city_list, g_ranking_count, &g_config);
    } else {
        ui_render_weather_widget(mem_dc, &rc, g_has_weather ? &g_weather : NULL, &g_config);
    }

    BitBlt(hdc, 0, 0, width, height, mem_dc, 0, 0, SRCCOPY);

    SelectObject(mem_dc, old_bmp);
    DeleteObject(mem_bmp);
    DeleteDC(mem_dc);
}

/* Main window procedure for the desktop weather widget. */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        SetLayeredWindowAttributes(hwnd, 0, WIDGET_ALPHA, LWA_ALPHA);
        apply_rounded_region(hwnd);
        SetTimer(hwnd, REFRESH_TIMER_ID, REFRESH_INTERVAL_MS, NULL);
        PostMessageW(hwnd, WM_APP_INITIAL_REFRESH, 0, 0);
        return 0;

    case WM_APP_INITIAL_REFRESH:
        refresh_all_weather(hwnd);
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
        save_widget_config();
        return 0;

    case WM_TIMER:
        if (wParam == REFRESH_TIMER_ID) {
            refresh_all_weather(hwnd);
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
        HDC hdc = BeginPaint(hwnd, &ps);
        paint_widget(hwnd, hdc);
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
        save_widget_config();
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

    init_data_paths();
    load_initial_state();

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
