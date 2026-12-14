#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gui.h"
#include "weather.h"
#include "utils.h"
#include "http.h"
#include "json.h"

/* Control IDs */
#define IDC_CITY_EDIT     101
#define IDC_FETCH_BUTTON  102
#define IDC_QUIT_BUTTON   103
#define IDC_CITY_LABEL    104
#define IDC_TEMP_LABEL    105
#define IDC_FEELS_LABEL   106
#define IDC_HUMIDITY_LABEL 107
#define IDC_WIND_LABEL    108
#define IDC_DESC_LABEL    109
#define IDC_STATUS_LABEL  110
#define IDC_GROUP_WEATHER 111
#define IDC_TITLE_LABEL   112

/* Window layout constants */
#define WIN_WIDTH  560
#define WIN_HEIGHT 460

/* Local copy of API key and initial city for the window procedure */
static const char *g_api_key = NULL;
static char g_initial_city[64] = {0};

/* Control handles */
static HWND h_city_edit = NULL;
static HWND h_city_prompt_label = NULL;  /* "City:" label next to edit box */
static HWND h_city_label = NULL;         /* "City: London" weather display */
static HWND h_temp_label = NULL;
static HWND h_feels_label = NULL;
static HWND h_humidity_label = NULL;
static HWND h_wind_label = NULL;
static HWND h_desc_label = NULL;
static HWND h_status_label = NULL;
static HWND h_title_label = NULL;
static HWND h_group_box = NULL;
static HWND h_fetch_button = NULL;
static HWND h_quit_button = NULL;

/* Original edit control procedure (for subclassing) */
static WNDPROC g_orig_edit_proc = NULL;

/* System font for crisp text rendering */
static HFONT g_ui_font = NULL;

/* Forward declarations */
static void do_fetch_city(const char *city);
static void set_control_font(HWND hwnd);
static void layout_controls(HWND hwnd);

/* Custom message for deferred initial fetch (posted after window is shown) */
#define WM_APP_FETCH_INITIAL (WM_APP + 1)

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

/* Update all weather display labels from a WeatherData struct. */
static void update_weather_display(const WeatherData *w) {
    char buf[256];

    snprintf(buf, sizeof(buf), "City: %s", w->city);
    SetWindowText(h_city_label, buf);

    snprintf(buf, sizeof(buf), "Temperature: %.1f C", w->temp);
    SetWindowText(h_temp_label, buf);

    snprintf(buf, sizeof(buf), "Feels Like: %.1f C", w->feels_like);
    SetWindowText(h_feels_label, buf);

    snprintf(buf, sizeof(buf), "Humidity: %d%%", w->humidity);
    SetWindowText(h_humidity_label, buf);

    snprintf(buf, sizeof(buf), "Wind: %.1f km/h", w->wind_speed);
    SetWindowText(h_wind_label, buf);

    snprintf(buf, sizeof(buf), "Condition: %s", w->description);
    SetWindowText(h_desc_label, buf);

    SetWindowText(h_status_label, "Weather data loaded.");
}

/* Show an error state in the display. */
static void show_fetch_error(const char *city) {
    SetWindowText(h_city_label, city[0] ? city : "(unknown)");
    SetWindowText(h_temp_label, "Temperature: --");
    SetWindowText(h_feels_label, "Feels Like: --");
    SetWindowText(h_humidity_label, "Humidity: --");
    SetWindowText(h_wind_label, "Wind: --");
    SetWindowText(h_desc_label, "Condition: fetch failed");
    SetWindowText(h_status_label, "Error: check API key or city name.");
}

/* Show the initial blank state. */
static void show_blank_state(void) {
    SetWindowText(h_city_label, "City: --");
    SetWindowText(h_temp_label, "Temperature: --");
    SetWindowText(h_feels_label, "Feels Like: --");
    SetWindowText(h_humidity_label, "Humidity: --");
    SetWindowText(h_wind_label, "Wind: --");
    SetWindowText(h_desc_label, "Condition: enter a city and click Fetch");
    SetWindowText(h_status_label, "Ready.");
}

/* Fetch weather when the user clicks Fetch or presses Enter. */
static void do_fetch_city(const char *city) {
    if (!city || city[0] == '\0') {
        SetWindowText(h_status_label, "Please type a city name.");
        return;
    }

    SetWindowText(h_status_label, "Fetching weather...");
    EnableWindow(h_fetch_button, FALSE);

    WeatherData *w = fetch_weather(city, g_api_key);
    if (w) {
        update_weather_display(w);
        free(w);
    } else {
        show_fetch_error(city);
    }

    EnableWindow(h_fetch_button, TRUE);
    SetFocus(h_city_edit);
}

/* Reposition all controls based on current window size.
 * Centers content horizontally and lays out vertically with
 * proper spacing so nothing drifts to the side on resize. */
static void layout_controls(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;

    int margin = 20;
    int label_h = 22;
    int edit_h = 26;
    int btn_h = 26;

    int center_x = w / 2;

    /* Title - centered */
    int title_w = 240;
    int title_x = center_x - title_w / 2;
    MoveWindow(h_title_label, title_x, margin, title_w, 30, TRUE);

    /* City label + edit + buttons row */
    int row_y = margin + 40;
    int city_label_w = 60;
    int city_edit_w = 220;
    int fetch_btn_w = 120;
    int quit_btn_w = 80;

    /* Total width of the row */
    int row_w = city_label_w + 10 + city_edit_w + 10 + fetch_btn_w + 10 + quit_btn_w;
    int row_x = center_x - row_w / 2;

    MoveWindow(h_city_prompt_label, row_x, row_y, city_label_w, label_h, TRUE);
    row_x += city_label_w + 10;
    MoveWindow(h_city_edit, row_x, row_y - 2, city_edit_w, edit_h, TRUE);
    row_x += city_edit_w + 10;
    MoveWindow(h_fetch_button, row_x, row_y, fetch_btn_w, btn_h, TRUE);
    row_x += fetch_btn_w + 10;
    MoveWindow(h_quit_button, row_x, row_y, quit_btn_w, btn_h, TRUE);

    /* Group box - spans most of width */
    int group_y = row_y + edit_h + 20;
    int group_w = w - 2 * margin;
    MoveWindow(h_group_box, margin, group_y, group_w, 150, TRUE);

    /* Weather labels inside group box */
    int inner_x = margin + 20;
    int inner_w = group_w - 40;
    int ly = group_y + 22;
    MoveWindow(h_city_label, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 4;
    MoveWindow(h_temp_label, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 4;
    MoveWindow(h_feels_label, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 4;
    MoveWindow(h_humidity_label, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 4;
    MoveWindow(h_wind_label, inner_x, ly, inner_w, label_h, TRUE);
    ly += label_h + 4;
    MoveWindow(h_desc_label, inner_x, ly, inner_w, label_h, TRUE);

    /* Status label below group box */
    int status_y = group_y + 150 + 14;
    MoveWindow(h_status_label, margin, status_y, inner_w, label_h, TRUE);
}

/* Window procedure for the main window. */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            /* Create a crisp system font for all controls. */
            g_ui_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

            /* Header title */
            h_title_label = CreateWindow("STATIC", "WEATHER CLI",
                WS_CHILD | WS_VISIBLE | SS_CENTER,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_TITLE_LABEL, NULL, NULL);
            set_control_font(h_title_label);

            /* City label (prompt next to edit box) */
            h_city_prompt_label = CreateWindow("STATIC", "City:",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_CITY_LABEL, NULL, NULL);
            set_control_font(h_city_prompt_label);

            /* City edit box */
            h_city_edit = CreateWindow("EDIT", g_initial_city,
                WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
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

            /* Weather group box */
            h_group_box = CreateWindow("BUTTON", "Weather Details",
                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_GROUP_WEATHER, NULL, NULL);
            set_control_font(h_group_box);

            /* --- Weather data labels --- */
            h_city_label = CreateWindow("STATIC", "City: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_CITY_LABEL, NULL, NULL);
            set_control_font(h_city_label);

            h_temp_label = CreateWindow("STATIC", "Temperature: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_TEMP_LABEL, NULL, NULL);
            set_control_font(h_temp_label);

            h_feels_label = CreateWindow("STATIC", "Feels Like: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_FEELS_LABEL, NULL, NULL);
            set_control_font(h_feels_label);

            h_humidity_label = CreateWindow("STATIC", "Humidity: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_HUMIDITY_LABEL, NULL, NULL);
            set_control_font(h_humidity_label);

            h_wind_label = CreateWindow("STATIC", "Wind: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_WIND_LABEL, NULL, NULL);
            set_control_font(h_wind_label);

            h_desc_label = CreateWindow("STATIC", "Condition: --",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_DESC_LABEL, NULL, NULL);
            set_control_font(h_desc_label);

            /* --- Status label --- */
            h_status_label = CreateWindow("STATIC", "Ready.",
                WS_CHILD | WS_VISIBLE,
                0, 0, 0, 0,
                hwnd, (HMENU)IDC_STATUS_LABEL, NULL, NULL);
            set_control_font(h_status_label);

            /* Do initial layout */
            layout_controls(hwnd);

            /* Show blank state - initial fetch is deferred via WM_APP_FETCH_INITIAL
             * posted from gui_run after the window is visible. */
            show_blank_state();

            SetFocus(h_city_edit);
            return 0;
        }

        case WM_SIZE: {
            layout_controls(hwnd);
            return 0;
        }

        case WM_APP_FETCH_INITIAL: {
            /* Deferred initial fetch after window is shown */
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
                    PostQuitMessage(0);
                    return 0;
                }
            }
            break;
        }

        case WM_DESTROY: {
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int gui_run(const char *api_key, const char *initial_city) {
    g_api_key = api_key;
    if (initial_city) {
        strncpy(g_initial_city, initial_city, sizeof(g_initial_city) - 1);
        g_initial_city[sizeof(g_initial_city) - 1] = '\0';
    }

    /* Initialize common controls for nicer-looking buttons/edits. */
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    /* Register window class. */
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

    /* Create the main window. */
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

    /* Post a deferred fetch message so the initial city is loaded after
     * the window is visible (avoids blocking WM_CREATE on network I/O). */
    if (g_initial_city[0] != '\0') {
        PostMessage(hwnd, WM_APP_FETCH_INITIAL, 0, 0);
    }

    /* Message loop. */
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}
