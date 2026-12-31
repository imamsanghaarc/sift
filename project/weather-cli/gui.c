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

/* Control IDs - Single AccuWeather panel */
#define IDC_A_CITY        111
#define IDC_A_TEMP        112
#define IDC_A_FEELS       113
#define IDC_A_REALFEEL    114
#define IDC_A_REALFEELSHADE 115
#define IDC_A_UV          116
#define IDC_A_WIND        117
#define IDC_A_WINDGUSTS   118
#define IDC_A_HUMID       119
#define IDC_A_INDOORHUMID 120
#define IDC_A_DEWPOINT    121
#define IDC_A_PRESSURE    122
#define IDC_A_CLOUDCOVER  123
#define IDC_A_VISIBILITY  124
#define IDC_A_CLOUDCEILING 125
#define IDC_A_DESC        126

/* Color constants */
#define COLOR_TITLE       RGB(0, 120, 215)
#define COLOR_TEMP        RGB(220, 50, 50)
#define COLOR_FEELS       RGB(200, 100, 50)
#define COLOR_REALFEEL    RGB(150, 50, 200)
#define COLOR_REALFEELSHADE RGB(120, 60, 180)
#define COLOR_UV          RGB(200, 100, 0)
#define COLOR_WIND        RGB(0, 100, 200)
#define COLOR_HUMID       RGB(0, 120, 0)
#define COLOR_DESC        RGB(60, 60, 60)

/* Window layout constants */
#define WIN_WIDTH  760
#define WIN_HEIGHT 1150

/* Minimum window size - enforced so labels never get squished or overlap */
#define MIN_WIN_WIDTH  700
#define MIN_WIN_HEIGHT 1050

/* Capped panel width - prevents stretching in fullscreen */
#define MAX_PANEL_W    520

/* Timer IDs */
#define TIMER_ID_CLOCK 1

/* Local copy of API keys and initial city */
static const char *g_accu_key = NULL;
static char g_initial_city[64] = {0};

/* Control handles */
static HWND h_city_edit = NULL;
static HWND h_city_prompt_label = NULL;
static HWND h_title_label = NULL;
static HWND h_time_label = NULL;
static HWND h_fetch_button = NULL;
static HWND h_quit_button = NULL;
static HWND h_status_label = NULL;

/* Single AccuWeather panel labels */
static HWND h_a_city = NULL;
static HWND h_a_temp = NULL;
static HWND h_a_feels = NULL;
static HWND h_a_realfeel = NULL;
static HWND h_a_realfeelshade = NULL;
static HWND h_a_uv = NULL;
static HWND h_a_wind = NULL;
static HWND h_a_windgusts = NULL;
static HWND h_a_humid = NULL;
static HWND h_a_indoorhumid = NULL;
static HWND h_a_dewpoint = NULL;
static HWND h_a_pressure = NULL;
static HWND h_a_cloudcover = NULL;
static HWND h_a_visibility = NULL;
static HWND h_a_cloudceiling = NULL;
static HWND h_a_desc = NULL;

/* Original edit control procedure */
static WNDPROC g_orig_edit_proc = NULL;

/* System font */
static HFONT g_ui_font = NULL;

/* Forward declarations */
static void do_fetch_city(const char *city);
static void set_control_font(HWND hwnd);
static void layout_controls(HWND hwnd);
static void update_accu_panel(const WeatherData *w);
static void show_accu_error(const char *city, const char *reason);
static void show_blank_state(void);
static void update_clock(HWND hwnd);

/* Subclass procedure for city edit - intercepts Enter key to auto-fetch */
static LRESULT CALLBACK CityEditSubclassProc(HWND hwnd, UINT msg,
                                              WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
        char buf[128];
        GetWindowTextA(hwnd, buf, sizeof(buf));
        do_fetch_city(buf);
        return 0; /* consumed - do not beep */
    }
    return CallWindowProc(g_orig_edit_proc, hwnd, msg, wParam, lParam);
}

/* Apply system font to a control */
static void set_control_font(HWND hwnd) {
    if (g_ui_font) {
        SendMessage(hwnd, WM_SETFONT, (WPARAM)g_ui_font, MAKELPARAM(TRUE, 0));
    }
}

/* Update the clock label with current local time */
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

/* Update single AccuWeather panel with all fields */
static void update_accu_panel(const WeatherData *w) {
    char buf[256];

    snprintf(buf, sizeof(buf), "City: %s", w->city);
    SetWindowText(h_a_city, buf);

    snprintf(buf, sizeof(buf), "Temperature: %.1f C", w->temp);
    SetWindowText(h_a_temp, buf);

    snprintf(buf, sizeof(buf), "Feels Like: %.1f C", w->feels_like);
    SetWindowText(h_a_feels, buf);

    snprintf(buf, sizeof(buf), "RealFeel®: %.1f C", w->real_feel);
    SetWindowText(h_a_realfeel, buf);

    snprintf(buf, sizeof(buf), "RealFeel Shade™: %.1f C", w->real_feel_shade);
    SetWindowText(h_a_realfeelshade, buf);

    snprintf(buf, sizeof(buf), "Max UV Index: %.1f", w->uv_index);
    SetWindowText(h_a_uv, buf);

    snprintf(buf, sizeof(buf), "Wind: %.1f km/h", w->wind_speed);
    SetWindowText(h_a_wind, buf);

    snprintf(buf, sizeof(buf), "Wind Gusts: %.1f km/h", w->wind_gusts);
    SetWindowText(h_a_windgusts, buf);

    snprintf(buf, sizeof(buf), "Humidity: %d%%", w->humidity);
    SetWindowText(h_a_humid, buf);

    snprintf(buf, sizeof(buf), "Indoor Humidity: %d%%", w->indoor_humidity);
    SetWindowText(h_a_indoorhumid, buf);

    snprintf(buf, sizeof(buf), "Dew Point: %.1f C", w->dew_point);
    SetWindowText(h_a_dewpoint, buf);

    snprintf(buf, sizeof(buf), "Pressure: ↑ %.0f mb", w->pressure);
    SetWindowText(h_a_pressure, buf);

    snprintf(buf, sizeof(buf), "Cloud Cover: %d%%", w->cloud_cover);
    SetWindowText(h_a_cloudcover, buf);

    snprintf(buf, sizeof(buf), "Visibility: %.1f km", w->visibility);
    SetWindowText(h_a_visibility, buf);

    snprintf(buf, sizeof(buf), "Cloud Ceiling: %.0f m", w->cloud_ceiling);
    SetWindowText(h_a_cloudceiling, buf);

    snprintf(buf, sizeof(buf), "Condition: %s", w->description);
    SetWindowText(h_a_desc, buf);
}

/* Show error state in AccuWeather panel */
static void show_accu_error(const char *city, const char *reason) {
    SetWindowText(h_a_city, city[0] ? city : "(unknown)");
    SetWindowText(h_a_temp, "Temperature: --");
    SetWindowText(h_a_feels, "Feels Like: --");
    SetWindowText(h_a_realfeel, "RealFeel®: --");
    SetWindowText(h_a_realfeelshade, "RealFeel Shade™: --");
    SetWindowText(h_a_uv, "Max UV Index: --");
    SetWindowText(h_a_wind, "Wind: --");
    SetWindowText(h_a_windgusts, "Wind Gusts: --");
    SetWindowText(h_a_humid, "Humidity: --");
    SetWindowText(h_a_indoorhumid, "Indoor Humidity: --");
    SetWindowText(h_a_dewpoint, "Dew Point: --");
    SetWindowText(h_a_pressure, "Pressure: --");
    SetWindowText(h_a_cloudcover, "Cloud Cover: --");
    SetWindowText(h_a_visibility, "Visibility: --");
    SetWindowText(h_a_cloudceiling, "Cloud Ceiling: --");
    SetWindowText(h_a_desc, reason ? reason : "Condition: fetch failed");
}

/* Show blank state in AccuWeather panel */
static void show_blank_state(void) {
    SetWindowText(h_a_city, "City: --");
    SetWindowText(h_a_temp, "Temperature: --");
    SetWindowText(h_a_feels, "Feels Like: --");
    SetWindowText(h_a_realfeel, "RealFeel®: --");
    SetWindowText(h_a_realfeelshade, "RealFeel Shade™: --");
    SetWindowText(h_a_uv, "Max UV Index: --");
    SetWindowText(h_a_wind, "Wind: --");
    SetWindowText(h_a_windgusts, "Wind Gusts: --");
    SetWindowText(h_a_humid, "Humidity: --");
    SetWindowText(h_a_indoorhumid, "Indoor Humidity: --");
    SetWindowText(h_a_dewpoint, "Dew Point: --");
    SetWindowText(h_a_pressure, "Pressure: --");
    SetWindowText(h_a_cloudcover, "Cloud Cover: --");
    SetWindowText(h_a_visibility, "Visibility: --");
    SetWindowText(h_a_cloudceiling, "Cloud Ceiling: --");
    SetWindowText(h_a_desc, "Condition: enter a city and click Fetch");

    SetWindowText(h_status_label, "Ready.");
}

/* Fetch weather from AccuWeather (primary only) */
static void do_fetch_city(const char *city) {
    if (!city || city[0] == '\0') {
        SetWindowText(h_status_label, "Please type a city name.");
        return;
    }

    SetWindowText(h_status_label, "Fetching weather...");
    EnableWindow(h_fetch_button, FALSE);

    if (g_accu_key && g_accu_key[0] != '\0') {
        WeatherData *w = fetch_weather_accuweather(city, g_accu_key);
        if (w) {
            update_accu_panel(w);
            free(w);
            SetWindowText(h_status_label, "Live data from AccuWeather.");
        } else {
            show_accu_error(city, "Condition: AccuWeather failed");
            SetWindowText(h_status_label, "AccuWeather failed. Check API key.");
        }
    } else {
        SetWindowText(h_a_city, "AccuWeather: no API key");
        SetWindowText(h_a_temp, "Temperature: --");
        SetWindowText(h_a_feels, "Feels Like: --");
        SetWindowText(h_a_realfeel, "RealFeel®: --");
        SetWindowText(h_a_realfeelshade, "RealFeel Shade™: --");
        SetWindowText(h_a_uv, "Max UV Index: --");
        SetWindowText(h_a_wind, "Wind: --");
        SetWindowText(h_a_windgusts, "Wind Gusts: --");
        SetWindowText(h_a_humid, "Humidity: --");
        SetWindowText(h_a_indoorhumid, "Indoor Humidity: --");
        SetWindowText(h_a_dewpoint, "Dew Point: --");
        SetWindowText(h_a_pressure, "Pressure: --");
        SetWindowText(h_a_cloudcover, "Cloud Cover: --");
        SetWindowText(h_a_visibility, "Visibility: --");
        SetWindowText(h_a_cloudceiling, "Cloud Ceiling: --");
        SetWindowText(h_a_desc, "Condition: set ACCUWEATHER_API_KEY");
        SetWindowText(h_status_label, "No AccuWeather API key configured.");
    }

    EnableWindow(h_fetch_button, TRUE);
    SetFocus(h_city_edit);
}

/* Layout controls - bulletproof, no overlap at any window size.
   Everything is centered horizontally. Panel width is capped so
   fullscreen/maximized windows never stretch labels too wide.
   Each label has generous height (40px) and gap (20px) so two-line
   text never overlaps the label below it. */
static void layout_controls(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    int center_x = w / 2;

    /* ---- Fixed sizes ---- */
    int title_w   = 300;
    int title_h   = 40;
    int clock_w   = 400;
    int clock_h   = 30;
    int row_h     = 40;
    int edit_h    = 34;
    int btn_h     = 34;
    int label_h   = 40;      /* generous height for two-line text */
    int gap       = 20;      /* gap between labels */
    int status_h  = 40;
    int margin    = 30;

    /* ---- Header: title and clock (centered at top) ---- */
    int title_x = center_x - title_w / 2;
    MoveWindow(h_title_label, title_x, margin, title_w, title_h, TRUE);

    int clock_x = center_x - clock_w / 2;
    MoveWindow(h_time_label, clock_x, margin + title_h + 10, clock_w, clock_h, TRUE);

    /* ---- City input row (centered) ---- */
    int city_label_w = 50;
    int city_edit_w  = 250;
    int fetch_btn_w  = 140;
    int quit_btn_w   = 90;
    int row_w        = city_label_w + 15 + city_edit_w + 15 + fetch_btn_w + 15 + quit_btn_w;
    int row_x        = center_x - row_w / 2;
    int row_y        = margin + title_h + clock_h + 40;

    MoveWindow(h_city_prompt_label, row_x, row_y, city_label_w, row_h, TRUE);
    row_x += city_label_w + 15;
    MoveWindow(h_city_edit, row_x, row_y + 3, city_edit_w, edit_h, TRUE);
    row_x += city_edit_w + 15;
    MoveWindow(h_fetch_button, row_x, row_y, fetch_btn_w, btn_h, TRUE);
    row_x += fetch_btn_w + 15;
    MoveWindow(h_quit_button, row_x, row_y, quit_btn_w, btn_h, TRUE);

    /* ---- Single panel area ---- */
    int panel_top      = row_y + row_h + 40;
    int status_band_h  = 80;        /* reserved space at bottom for status */
    int panel_bottom   = h - status_band_h;
    int panel_h        = panel_bottom - panel_top;
    if (panel_h < 900) panel_h = 900;

    /* Cap panel width so fullscreen never stretches labels absurdly wide */
    int panel_w = w - 2 * margin;
    if (panel_w > MAX_PANEL_W) panel_w = MAX_PANEL_W;
    if (panel_w < 300) panel_w = 300;

    /* Center the single panel horizontally */
    int panel_x = center_x - panel_w / 2;

    HWND h_panel = GetDlgItem(hwnd, 200);
    MoveWindow(h_panel, panel_x, panel_top, panel_w, panel_h, TRUE);

    /* ---- Labels inside the panel ----
       Vertically centered within the panel, left-aligned.
       16 labels with 40px height + 20px gap each. */
    int inner_x = 30;           /* inset from panel's left edge */
    int inner_w = panel_w - 60; /* width inside panel borders */

    int label_count = 16;
    int content_h   = label_count * label_h + (label_count - 1) * gap;

    int panel_content_top = panel_top + 30;
    int content_start_y   = panel_content_top;
    if (panel_h > content_h + 60) {
        content_start_y = panel_content_top + (panel_h - content_h - 60) / 2;
    }

    int ly = content_start_y;
    MoveWindow(h_a_city,            panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_temp,            panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_feels,           panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_realfeel,        panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_realfeelshade,   panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_uv,              panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_wind,            panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_windgusts,       panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_humid,           panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_indoorhumid,     panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_dewpoint,        panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_pressure,        panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_cloudcover,      panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_visibility,      panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_cloudceiling,    panel_x + inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + gap;
    MoveWindow(h_a_desc,            panel_x + inner_x, ly, inner_w, label_h, TRUE);

    /* ---- Status label - fixed at bottom, never overlaps panel ----
       Placed in the reserved bottom band with clear clearance. */
    int status_y = panel_bottom - status_h / 2;
    MoveWindow(h_status_label, margin, status_y, w - 2 * margin, status_h, TRUE);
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

            /* City prompt label */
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
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_FETCH_BUTTON, NULL, NULL);
            set_control_font(h_fetch_button);

            /* Quit button */
            h_quit_button = CreateWindow("BUTTON", "Quit",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_QUIT_BUTTON, NULL, NULL);
            set_control_font(h_quit_button);

            /* Single panel border (AccuWeather only) */
            CreateWindow("BUTTON", "AccuWeather",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                0, 0, 0, 0,
                hwnd, (HMENU)200, NULL, NULL);
            set_control_font(GetDlgItem(hwnd, 200));

            /* AccuWeather panel labels - all fields with names */
            h_a_city = CreateWindow("STATIC", "City: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_CITY, NULL, NULL);
            set_control_font(h_a_city);

            h_a_temp = CreateWindow("STATIC", "Temperature: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_TEMP, NULL, NULL);
            set_control_font(h_a_temp);

            h_a_feels = CreateWindow("STATIC", "Feels Like: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_FEELS, NULL, NULL);
            set_control_font(h_a_feels);

            h_a_realfeel = CreateWindow("STATIC", "RealFeel®: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_REALFEEL, NULL, NULL);
            set_control_font(h_a_realfeel);

            h_a_realfeelshade = CreateWindow("STATIC", "RealFeel Shade™: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_REALFEELSHADE, NULL, NULL);
            set_control_font(h_a_realfeelshade);

            h_a_uv = CreateWindow("STATIC", "Max UV Index: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_UV, NULL, NULL);
            set_control_font(h_a_uv);

            h_a_wind = CreateWindow("STATIC", "Wind: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_WIND, NULL, NULL);
            set_control_font(h_a_wind);

            h_a_windgusts = CreateWindow("STATIC", "Wind Gusts: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_WINDGUSTS, NULL, NULL);
            set_control_font(h_a_windgusts);

            h_a_humid = CreateWindow("STATIC", "Humidity: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_HUMID, NULL, NULL);
            set_control_font(h_a_humid);

            h_a_indoorhumid = CreateWindow("STATIC", "Indoor Humidity: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_INDOORHUMID, NULL, NULL);
            set_control_font(h_a_indoorhumid);

            h_a_dewpoint = CreateWindow("STATIC", "Dew Point: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_DEWPOINT, NULL, NULL);
            set_control_font(h_a_dewpoint);

            h_a_pressure = CreateWindow("STATIC", "Pressure: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_PRESSURE, NULL, NULL);
            set_control_font(h_a_pressure);

            h_a_cloudcover = CreateWindow("STATIC", "Cloud Cover: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_CLOUDCOVER, NULL, NULL);
            set_control_font(h_a_cloudcover);

            h_a_visibility = CreateWindow("STATIC", "Visibility: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_VISIBILITY, NULL, NULL);
            set_control_font(h_a_visibility);

            h_a_cloudceiling = CreateWindow("STATIC", "Cloud Ceiling: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_CLOUDCEILING, NULL, NULL);
            set_control_font(h_a_cloudceiling);

            h_a_desc = CreateWindow("STATIC", "Condition: --",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_A_DESC, NULL, NULL);
            set_control_font(h_a_desc);

            /* Status label */
            h_status_label = CreateWindow("STATIC", "Ready.",
                WS_CHILD | WS_VISIBLE | SS_CENTER,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_STATUS_LABEL, NULL, NULL);
            set_control_font(h_status_label);

            layout_controls(hwnd);
            show_blank_state();

            SetFocus(h_city_edit);
            return 0;
        }

        case WM_GETMINMAXINFO: {
            /* Prevent the window from being resized smaller than the controls need */
            MINMAXINFO *mmi = (MINMAXINFO *)lParam;
            mmi->ptMinTrackSize.x = MIN_WIN_WIDTH;
            mmi->ptMinTrackSize.y = MIN_WIN_HEIGHT;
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
            if (hwndStatic == h_a_temp) {
                SetTextColor(hdcStatic, COLOR_TEMP);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_feels) {
                SetTextColor(hdcStatic, COLOR_FEELS);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_realfeel) {
                SetTextColor(hdcStatic, COLOR_REALFEEL);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_realfeelshade) {
                SetTextColor(hdcStatic, COLOR_REALFEELSHADE);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_uv) {
                SetTextColor(hdcStatic, COLOR_UV);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_wind) {
                SetTextColor(hdcStatic, COLOR_WIND);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_windgusts) {
                SetTextColor(hdcStatic, COLOR_WIND);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_humid) {
                SetTextColor(hdcStatic, COLOR_HUMID);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_indoorhumid) {
                SetTextColor(hdcStatic, COLOR_HUMID);
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_dewpoint) {
                SetTextColor(hdcStatic, RGB(100, 100, 100));
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_pressure) {
                SetTextColor(hdcStatic, RGB(100, 100, 100));
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_cloudcover) {
                SetTextColor(hdcStatic, RGB(100, 100, 100));
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_visibility) {
                SetTextColor(hdcStatic, RGB(100, 100, 100));
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_cloudceiling) {
                SetTextColor(hdcStatic, RGB(100, 100, 100));
                SetBkMode(hdcStatic, TRANSPARENT);
                return (INT_PTR)GetStockObject(NULL_BRUSH);
            }
            if (hwndStatic == h_a_desc) {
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
    (void)owm_key; /* OpenWeatherMap removed - AccuWeather only */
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
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    if (!RegisterClass(&wc)) {
        fprintf(stderr, "Failed to register window class.\n");
        return 1;
    }

    HWND hwnd = CreateWindowEx(
        WS_EX_CONTROLPARENT,
        CLASS_NAME,
        "Weather CLI - AccuWeather",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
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