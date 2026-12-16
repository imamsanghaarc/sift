#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "gui.h"
#include "weather.h"
#include "utils.h"
#include "http.h"
#include "json.h"

/* Control IDs */
#define IDC_CITY_EDIT     101
#define IDC_FETCH_BUTTON  102
#define IDC_QUIT_BUTTON   103
#define IDC_STATUS_LABEL  104
#define IDC_TITLE_LABEL   105
#define IDC_CITY_LABEL    106
#define IDC_TIME_LABEL    107

/* Custom message for deferred initial fetch */
#define WM_APP_FETCH_INITIAL (WM_APP + 1)

/* Panel IDs (left = AccuWeather primary, right = OpenWeatherMap fallback) */
#define PANEL_LEFT  0   /* AccuWeather - primary */
#define PANEL_RIGHT 1   /* OpenWeatherMap - fallback/comparison */

/* Control IDs within left panel (AccuWeather) */
#define IDC_L_CITY    111
#define IDC_L_TEMP    112
#define IDC_L_FEELS   113
#define IDC_L_HUMID   116
#define IDC_L_WIND    118
#define IDC_L_DESC    124

/* Control IDs within right panel (OpenWeatherMap) */
#define IDC_R_CITY    131
#define IDC_R_TEMP    132
#define IDC_R_FEELS   133
#define IDC_R_HUMID   134
#define IDC_R_WIND    135
#define IDC_R_DESC    136

/* Color constants (COLORREF) */
#define COLOR_TITLE       RGB(0, 120, 215)    /* Windows blue */
#define COLOR_TEMP        RGB(220, 50, 50)    /* Red for temperature */
#define COLOR_FEELS       RGB(200, 100, 50)   /* Orange for feels like */
#define COLOR_HUMID       RGB(0, 120, 0)      /* Green for humidity */
#define COLOR_WIND        RGB(0, 100, 200)    /* Blue for wind */
#define COLOR_DESC        RGB(60, 60, 60)     /* Dark gray for description */

/* Window layout constants */
#define WIN_WIDTH  700
#define WIN_HEIGHT 500

/* Timer IDs */
#define TIMER_ID_CLOCK 1

/* Local copy of API keys and initial city */
static const char *g_owm_key = NULL;
static const char *g_accu_key = NULL;
static char g_initial_city[64] = {0};

/* Control handles */
static HWND h_city_edit = NULL;
static HWND h_city_prompt_label = NULL;
static HWND h_title_label = NULL;
static HWND h_time_label = NULL;      /* Live clock */
static HWND h_fetch_button = NULL;
static HWND h_quit_button = NULL;
static HWND h_status_label = NULL;

/* Left panel (AccuWeather) labels */
static HWND h_l_city = NULL;
static HWND h_l_temp = NULL;
static HWND h_l_feels = NULL;
static HWND h_l_humid = NULL;
static HWND h_l_wind = NULL;
static HWND h_l_desc = NULL;

/* Right panel (OpenWeatherMap) labels */
static HWND h_r_city = NULL;
static HWND h_r_temp = NULL;
static HWND h_r_feels = NULL;
static HWND h_r_humid = NULL;
static HWND h_r_wind = NULL;
static HWND h_r_desc = NULL;

/* Original edit control procedure (for subclassing) */
static WNDPROC g_orig_edit_proc = NULL;

/* System font for crisp text rendering */
static HFONT g_ui_font = NULL;

/* Forward declarations */
static void do_fetch_city(const char *city);
static void set_control_font(HWND hwnd);
static void layout_controls(HWND hwnd);
static void update_left_panel(const WeatherData *w);
static void update_right_panel(const WeatherData *w);
static void show_left_error(const char *city, const char *reason);
static void show_right_error(const char *city, const char *reason);
static void show_blank_state(void);
static void update_clock(HWND hwnd);

/* Subclass procedure for the city edit control:
 * intercepts WM_KEYDOWN for VK_RETURN to auto-fetch weather. */
static LRESULT CALLBACK CityEditSubclassProc(HWND hwnd, UINT msg,
                                              WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
        char buf[128];
        GetWindowTextA(hwnd, buf, sizeof(buf));
        do_fetch_city(buf);
        return 0; /* consumed - don't beep */
    }
    return CallWindowProc(g_orig_edit_proc, hwnd, msg, wParam, lParam);
}

/* Apply the crisp system font to a control. */
static void set_control_font(HWND hwnd) {
    if (g_ui_font) {
        SendMessage(hwnd, WM_SETFONT, (WPARAM)g_ui_font, MAKELPARAM(TRUE, 0));
    }
}

/* Update the clock label with current local time. */
static void update_clock(HWND hwnd) {
    (void)hwnd;
    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    char buf[64];
    if (tm_now) {
        strftime(buf, sizeof(buf), "%A, %B %d, %Y  %I:%M:%S %p", tm_now);
    } else {
        strcpy(buf, "Time unavailable");
    }
    SetWindowText(h_time_label, buf);
}

/* Update left panel (AccuWeather) with basic fields */
static void update_left_panel(const WeatherData *w) {
    char buf[256];
    snprintf(buf, sizeof(buf), "City: %s", w->city);
    SetWindowText(h_l_city, buf);
    snprintf(buf, sizeof(buf), "Temperature: %.1f C", w->temp);
    SetWindowText(h_l_temp, buf);
    snprintf(buf, sizeof(buf), "Feels Like: %.1f C", w->feels_like);
    SetWindowText(h_l_feels, buf);
    snprintf(buf, sizeof(buf), "Humidity: %d%%", w->humidity);
    SetWindowText(h_l_humid, buf);
    snprintf(buf, sizeof(buf), "Wind: %.1f km/h", w->wind_speed);
    SetWindowText(h_l_wind, buf);
    snprintf(buf, sizeof(buf), "Condition: %s", w->description);
    SetWindowText(h_l_desc, buf);
}

/* Update right panel (OpenWeatherMap) with basic fields */
static void update_right_panel(const WeatherData *w) {
    char buf[256];
    snprintf(buf, sizeof(buf), "City: %s", w->city);
    SetWindowText(h_r_city, buf);
    snprintf(buf, sizeof(buf), "Temperature: %.1f C", w->temp);
    SetWindowText(h_r_temp, buf);
    snprintf(buf, sizeof(buf), "Feels Like: %.1f C", w->feels_like);
    SetWindowText(h_r_feels, buf);
    snprintf(buf, sizeof(buf), "Humidity: %d%%", w->humidity);
    SetWindowText(h_r_humid, buf);
    snprintf(buf, sizeof(buf), "Wind: %.1f km/h", w->wind_speed);
    SetWindowText(h_r_wind, buf);
    snprintf(buf, sizeof(buf), "Condition: %s", w->description);
    SetWindowText(h_r_desc, buf);
}

/* Show error in left panel */
static void show_left_error(const char *city, const char *reason) {
    SetWindowText(h_l_city, city[0] ? city : "(unknown)");
    SetWindowText(h_l_temp, "Temperature: --");
    SetWindowText(h_l_feels, "Feels Like: --");
    SetWindowText(h_l_humid, "Humidity: --");
    SetWindowText(h_l_wind, "Wind: --");
    SetWindowText(h_l_desc, reason ? reason : "Condition: fetch failed");
}

/* Show error in right panel */
static void show_right_error(const char *city, const char *reason) {
    SetWindowText(h_r_city, city[0] ? city : "(unknown)");
    SetWindowText(h_r_temp, "Temperature: --");
    SetWindowText(h_r_feels, "Feels Like: --");
    SetWindowText(h_r_humid, "Humidity: --");
    SetWindowText(h_r_wind, "Wind: --");
    SetWindowText(h_r_desc, reason ? reason : "Condition: fetch failed");
}

/* Show blank state in both panels */
static void show_blank_state(void) {
    SetWindowText(h_l_city, "City: --");
    SetWindowText(h_l_temp, "Temperature: --");
    SetWindowText(h_l_feels, "Feels Like: --");
    SetWindowText(h_l_humid, "Humidity: --");
    SetWindowText(h_l_wind, "Wind: --");
    SetWindowText(h_l_desc, "Condition: enter a city and click Fetch");

    SetWindowText(h_r_city, "City: --");
    SetWindowText(h_r_temp, "Temperature: --");
    SetWindowText(h_r_feels, "Feels Like: --");
    SetWindowText(h_r_humid, "Humidity: --");
    SetWindowText(h_r_wind, "Wind: --");
    SetWindowText(h_r_desc, "Condition: enter a city and click Fetch");

    SetWindowText(h_status_label, "Ready.");
}

/* Fetch weather: try AccuWeather first, fall back to OpenWeatherMap. */
static void do_fetch_city(const char *city) {
    if (!city || city[0] == '\0') {
        SetWindowText(h_status_label, "Please type a city name.");
        return;
    }

    SetWindowText(h_status_label, "Fetching weather...");
    EnableWindow(h_fetch_button, FALSE);

    int accu_ok = 0;
    int owm_ok = 0;

    /* Try AccuWeather first (primary) */
    if (g_accu_key && g_accu_key[0] != '\0') {
        WeatherData *w = fetch_weather_accuweather(city, g_accu_key);
        if (w) {
            update_left_panel(w);
            free(w);
            accu_ok = 1;
        } else {
            show_left_error(city, "Condition: AccuWeather failed");
        }
    } else {
        SetWindowText(h_l_city, "AccuWeather: no API key");
        SetWindowText(h_l_temp, "Temperature: --");
        SetWindowText(h_l_feels, "Feels Like: --");
        SetWindowText(h_l_humid, "Humidity: --");
        SetWindowText(h_l_wind, "Wind: --");
        SetWindowText(h_l_desc, "Condition: set ACCUWEATHER_API_KEY");
    }

    /* Always try OpenWeatherMap too (for comparison) */
    if (g_owm_key && g_owm_key[0] != '\0') {
        WeatherData *w = fetch_weather(city, g_owm_key);
        if (w) {
            update_right_panel(w);
            free(w);
            owm_ok = 1;
        } else {
            show_right_error(city, "Condition: OpenWeatherMap failed");
        }
    } else {
        SetWindowText(h_r_city, "OpenWeatherMap: no API key");
        SetWindowText(h_r_temp, "Temperature: --");
        SetWindowText(h_r_feels, "Feels Like: --");
        SetWindowText(h_r_humid, "Humidity: --");
        SetWindowText(h_r_wind, "Wind: --");
        SetWindowText(h_r_desc, "Condition: set WEATHER_API_KEY");
    }

    if (accu_ok && owm_ok) {
        SetWindowText(h_status_label, "Live data from both providers.");
    } else if (accu_ok) {
        SetWindowText(h_status_label, "Live data from AccuWeather (primary).");
    } else if (owm_ok) {
        SetWindowText(h_status_label, "Live data from OpenWeatherMap (fallback).");
    } else {
        SetWindowText(h_status_label, "Both providers failed. Check API keys.");
    }

    EnableWindow(h_fetch_button, TRUE);
    SetFocus(h_city_edit);
}

/* Reposition all controls based on current window size. */
static void layout_controls(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    int margin = 30;
    int label_h = 26;
    int edit_h = 26;
    int btn_h = 28;

    int center_x = w / 2;

    /* Header title - centered at top */
    int title_w = 260;
    int title_x = center_x - title_w / 2;
    MoveWindow(h_title_label, title_x, margin, title_w, 34, TRUE);

    /* Clock - centered under title */
    int clock_w = 300;
    int clock_x = center_x - clock_w / 2;
    MoveWindow(h_time_label, clock_x, margin + 42, clock_w, label_h, TRUE);

    /* City input row - centered */
    int row_y = margin + 80;
    int city_label_w = 50;
    int city_edit_w = 200;
    int fetch_btn_w = 130;
    int quit_btn_w = 80;

    int row_w = city_label_w + 15 + city_edit_w + 15 + fetch_btn_w + 15 + quit_btn_w;
    int row_x = center_x - row_w / 2;

    MoveWindow(h_city_prompt_label, row_x, row_y, city_label_w, label_h, TRUE);
    row_x += city_label_w + 15;
    MoveWindow(h_city_edit, row_x, row_y - 2, city_edit_w, edit_h, TRUE);
    row_x += city_edit_w + 15;
    MoveWindow(h_fetch_button, row_x, row_y, fetch_btn_w, btn_h, TRUE);
    row_x += fetch_btn_w + 15;
    MoveWindow(h_quit_button, row_x, row_y, quit_btn_w, btn_h, TRUE);

    /* Two panels side by side */
    int panel_top = row_y + edit_h + 45;
    int panel_h = h - panel_top - 75;
    int panel_w = (w - 3 * margin) / 2;

    /* Left panel (AccuWeather) */
    HWND h_left_panel = GetDlgItem(hwnd, 200);
    MoveWindow(h_left_panel, margin, panel_top, panel_w, panel_h, TRUE);

    /* Right panel (OpenWeatherMap) */
    HWND h_right_panel = GetDlgItem(hwnd, 201);
    MoveWindow(h_right_panel, margin * 2 + panel_w, panel_top, panel_w, panel_h, TRUE);

    /* Left panel labels - stacked vertically with generous spacing */
    int inner_x = margin + 30;
    int inner_w = panel_w - 60;
    int ly = panel_top + 40;
    MoveWindow(h_l_city, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_l_temp, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_l_feels, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_l_humid, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_l_wind, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_l_desc, inner_x, ly, inner_w, label_h, TRUE);

    /* Right panel labels - stacked vertically */
    int rx = margin * 2 + panel_w + 30;
    ly = panel_top + 40;
    MoveWindow(h_r_city, rx, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_r_temp, rx, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_r_feels, rx, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_r_humid, rx, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_r_wind, rx, ly, inner_w, label_h, TRUE);
    ly += label_h + 8;
    MoveWindow(h_r_desc, rx, ly, inner_w, label_h, TRUE);

    /* Status label - well below panels */
    int status_y = panel_top + panel_h + 25;
    MoveWindow(h_status_label, margin, status_y, w - 2 * margin, label_h, TRUE);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_ui_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

            /* Header title */
            h_title_label = CreateWindow("STATIC", "WEATHER CLI",
                WS_CHILD | WS_VISIBLE | SS_CENTER,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_TITLE_LABEL, NULL, NULL);
            set_control_font(h_title_label);

            /* Clock label */
            h_time_label = CreateWindow("STATIC", "",
                WS_CHILD | WS_VISIBLE | SS_CENTER,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_TIME_LABEL, NULL, NULL);
            set_control_font(h_time_label);

            /* City label (prompt) */
            h_city_prompt_label = CreateWindow("STATIC", "City:",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_CITY_LABEL, NULL, NULL);
            set_control_font(h_city_prompt_label);

            /* City edit box */
            h_city_edit = CreateWindow("EDIT", g_initial_city,
                WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_WANTRETURN,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_CITY_EDIT, NULL, NULL);
            set_control_font(h_city_edit);

            /* Subclass the edit control to intercept Enter key */
            g_orig_edit_proc = (WNDPROC)SetWindowLongPtr(h_city_edit,
                GWLP_WNDPROC, (LONG_PTR)CityEditSubclassProc);

            /* Fetch button */
            h_fetch_button = CreateWindow("BUTTON", "Fetch Weather",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_FETCH_BUTTON, NULL, NULL);
            set_control_font(h_fetch_button);

            /* Quit button */
            h_quit_button = CreateWindow("BUTTON", "Quit",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_QUIT_BUTTON, NULL, NULL);
            set_control_font(h_quit_button);

            /* Left panel border (AccuWeather) */
            CreateWindow("BUTTON", "AccuWeather (Primary)",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                0, 0, 0, 0,
                hwnd, (HMENU)200, NULL, NULL);
            set_control_font(GetDlgItem(hwnd, 200));

            /* Right panel border (OpenWeatherMap) */
            CreateWindow("BUTTON", "OpenWeatherMap (Fallback)",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                0, 0, 0, 0,
                hwnd, (HMENU)201, NULL, NULL);
            set_control_font(GetDlgItem(hwnd, 201));

            /* Left panel labels */
            h_l_city = CreateWindow("STATIC", "City: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_L_CITY, NULL, NULL);
            set_control_font(h_l_city);

            h_l_temp = CreateWindow("STATIC", "Temperature: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_L_TEMP, NULL, NULL);
            set_control_font(h_l_temp);

            h_l_feels = CreateWindow("STATIC", "Feels Like: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_L_FEELS, NULL, NULL);
            set_control_font(h_l_feels);

            h_l_humid = CreateWindow("STATIC", "Humidity: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_L_HUMID, NULL, NULL);
            set_control_font(h_l_humid);

            h_l_wind = CreateWindow("STATIC", "Wind: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_L_WIND, NULL, NULL);
            set_control_font(h_l_wind);

            h_l_desc = CreateWindow("STATIC", "Condition: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_L_DESC, NULL, NULL);
            set_control_font(h_l_desc);

            /* Right panel labels */
            h_r_city = CreateWindow("STATIC", "City: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_R_CITY, NULL, NULL);
            set_control_font(h_r_city);

            h_r_temp = CreateWindow("STATIC", "Temperature: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_R_TEMP, NULL, NULL);
            set_control_font(h_r_temp);

            h_r_feels = CreateWindow("STATIC", "Feels Like: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_R_FEELS, NULL, NULL);
            set_control_font(h_r_feels);

            h_r_humid = CreateWindow("STATIC", "Humidity: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_R_HUMID, NULL, NULL);
            set_control_font(h_r_humid);

            h_r_wind = CreateWindow("STATIC", "Wind: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_R_WIND, NULL, NULL);
            set_control_font(h_r_wind);

            h_r_desc = CreateWindow("STATIC", "Condition: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_R_DESC, NULL, NULL);
            set_control_font(h_r_desc);

            /* Status label */
            h_status_label = CreateWindow("STATIC", "Ready.",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_STATUS_LABEL, NULL, NULL);
            set_control_font(h_status_label);

            /* Initial layout */
            layout_controls(hwnd);
            show_blank_state();

            SetFocus(h_city_edit);
            return 0;
        }

        case WM_SIZE: {
            layout_controls(hwnd);
            return 0;
        }

        case WM_CTLCOLORSTATIC: {
            HDC hdcStatic = (HDC)wParam;
            HWND hwndStatic = (HWND)lParam;

            if (hwndStatic == h_title_label) {
                SetTextColor(hdcStatic, COLOR_TITLE);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_time_label) {
                SetTextColor(hdcStatic, RGB(80, 80, 80));
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_l_temp || hwndStatic == h_r_temp) {
                SetTextColor(hdcStatic, COLOR_TEMP);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_l_feels || hwndStatic == h_r_feels) {
                SetTextColor(hdcStatic, COLOR_FEELS);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_l_humid || hwndStatic == h_r_humid) {
                SetTextColor(hdcStatic, COLOR_HUMID);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_l_wind || hwndStatic == h_r_wind) {
                SetTextColor(hdcStatic, COLOR_WIND);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_l_desc || hwndStatic == h_r_desc) {
                SetTextColor(hdcStatic, COLOR_DESC);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            SetTextColor(hdcStatic, RGB(0, 0, 0));
            SetBkMode(hdcStatic, TRANSPARENT);
            return (INT_PTR)GetStockObject(NULL_BRUSH);
        }

        case WM_APP_FETCH_INITIAL: {
            if (g_initial_city[0] != '\0') {
                do_fetch_city(g_initial_city);
            } else {
                show_blank_state();
            }
            return 0;
        }

        case WM_COMMAND: {
            switch (LOWORD(wParam)) {
                case IDC_FETCH_BUTTON: {
                    char buf[128];
                    GetWindowTextA(h_city_edit, buf, sizeof(buf));
                    do_fetch_city(buf);
                    return 0;
                }
                case IDC_QUIT_BUTTON: {
                    DestroyWindow(hwnd);
                    return 0;
                }
            }
            break;
        }

        case WM_DESTROY: {
            KillTimer(hwnd, TIMER_ID_CLOCK);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int gui_run(const char *owm_key, const char *accu_key, const char *initial_city) {
    g_owm_key = owm_key;
    g_accu_key = accu_key;
    if (initial_city) {
        strncpy(g_initial_city, initial_city, sizeof(g_initial_city) - 1);
        g_initial_city[sizeof(g_initial_city) - 1] = '\0';
    }

    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    const char CLASS_NAME[] = "WeatherCLIWindowClass";

    WNDCLASS wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    if (!RegisterClass(&wc)) {
        fprintf(stderr, "Failed to register window class.\n");
        return 1;
    }

    HWND hwnd = CreateWindowEx(
        0,
        CLASS_NAME,
        "Weather CLI",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        WIN_WIDTH, WIN_HEIGHT,
        NULL, NULL, GetModuleHandle(NULL), NULL
    );

    if (!hwnd) {
        fprintf(stderr, "Failed to create window.\n");
        return 1;
    }

    SetTimer(hwnd, TIMER_ID_CLOCK, 1000, NULL);
    update_clock(hwnd);

    if (g_initial_city[0] != '\0') {
        PostMessage(hwnd, WM_APP_FETCH_INITIAL, 0, 0);
    }

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}
