#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tui.h"
#include "weather.h"
#include "utils.h"
#include "opentui.h"

#if defined(_WIN32) || defined(__CYGWIN__)
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WINVER
#define WINVER 0x0600
#endif
/* Manual declarations to avoid header/include-order issues with MinGW. */
typedef void* HANDLE;
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
typedef short SHORT;
typedef unsigned short WORD;
typedef struct { SHORT X, Y; } COORD;
typedef struct { SHORT Left, Top, Right, Bottom; } SMALL_RECT;
typedef struct {
    COORD dwSize;
    COORD dwCursorPosition;
    WORD wAttributes;
    SMALL_RECT srWindow;
    COORD dwMaximumWindowSize;
} CONSOLE_SCREEN_BUFFER_INFO;
int __stdcall GetConsoleScreenBufferInfo(HANDLE, CONSOLE_SCREEN_BUFFER_INFO*);
HANDLE __stdcall GetStdHandle(unsigned long);
#define STD_OUTPUT_HANDLE ((unsigned long)0xFFFFFFF5)
#endif

#define RECORD(type) .struct_size = sizeof(type), .abi_version = OT_CONTEXT_ABI_VERSION
#define CHECK(call) do { if (!check(#call, (call))) goto cleanup; } while (0)

static int check(const char *operation, ot_status status) {
    if (status == OT_OK) return 1;
    fprintf(stderr, "%s returned %d\n", operation, (int)status);
    return 0;
}

static ot_status submit_frame(ot_context *context, const ot_handle *session, uint32_t *outcome) {
    const uint16_t background[4] = {8, 8, 12, 255};
    ot_scene_frame_request frame = {0};
    frame.struct_size = sizeof(frame);
    frame.abi_version = OT_CONTEXT_ABI_VERSION;
    ot_status status = ot_scene_paint(context, session, background, 0, 0, &frame);
    if (status != OT_OK) return status;
    return ot_scene_frame_commit(context, session, &frame, 0, outcome);
}

static int present(ot_context *context, const ot_handle *session) {
    uint32_t outcome = 0;
    ot_status st = submit_frame(context, session, &outcome);
    if (st != OT_OK) {
        /* Non-fatal: frame may still have painted. Continue to drain output. */
        fprintf(stderr, "(frame status %d, continuing)\n", (int)st);
    }
    uint32_t written = 0;
    st = ot_session_drain_stdout(context, session, 65536, &written);
    if (st != OT_OK) {
        fprintf(stderr, "ot_session_drain_stdout failed\n");
        return 0;
    }
    return 1;
}

static ot_status set_text(ot_context *context, const ot_handle *node, const char *text) {
    ot_status st = ot_scene_set_text(context, node, (const uint8_t *)text, (uint32_t)strlen(text));
    if (st != OT_OK) {
        fprintf(stderr, "ot_scene_set_text(%s) = %d\n", text, (int)st);
    }
    return st;
}

static void strip_newline(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = '\0';
}

/* Detect actual terminal dimensions using the Windows console API.
 * Returns width and height in terminal cells via out_width / out_height.
 * Returns 1 on success, 0 on failure. */
static int detect_terminal_size(uint32_t *out_width, uint32_t *out_height) {
#if defined(_WIN32) || defined(__CYGWIN__)
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) return 0;
    if (!GetConsoleScreenBufferInfo(hOut, &csbi)) return 0;
    /* Use the visible window dimensions, not the buffer size. */
    *out_width = (uint32_t)(csbi.srWindow.Right - csbi.srWindow.Left + 1);
    *out_height = (uint32_t)(csbi.srWindow.Bottom - csbi.srWindow.Top + 1);
    return 1;
#else
    (void)out_width;
    (void)out_height;
    return 0;
#endif
}

int tui_run(const char *api_key, const char *initial_city) {
    int result = 1;
    ot_context *context = NULL;
    ot_handle session = {0}, root = {0};

    /* Layout nodes */
    ot_handle header_box = {0}, title = {0}, subtitle = {0};
    ot_handle card_box = {0}, city_text = {0}, temp_text = {0}, feels_text = {0};
    ot_handle humidity_text = {0}, wind_text = {0}, desc_text = {0};
    ot_handle input_box = {0}, input_line = {0}, hint_line = {0};

    char city[64] = {0};
    char input_buf[128] = {0};

    if (initial_city) {
        strncpy(city, initial_city, sizeof(city) - 1);
    }

    /* Detect actual terminal dimensions so the UI fills the whole viewport. */
    uint32_t term_width = 80, term_height = 24;
    if (!detect_terminal_size(&term_width, &term_height)) {
        fprintf(stderr, "notice: could not detect terminal size, using 80x24 fallback\n");
    }

    const ot_context_options owner = {
        RECORD(ot_context_options), .object_capacity = 24, .render_cells_max = 100000,
    };
    const ot_session_options output = {
        RECORD(ot_session_options), .chunk_size = 4096, .span_capacity = 6, .max_bytes = 32768,
    };
    const ot_session_renderer_options renderer = {
        RECORD(ot_session_renderer_options),
        .width = term_width,
        .height = term_height,
        .remote = 1, /* OT_SESSION_REMOTE_LOCAL: inherit local terminal environment */
    };

    CHECK(ot_context_create(&owner, &context));
    CHECK(ot_session_create(context, &output, &session));
    CHECK(ot_session_attach_renderer(context, &session, &renderer));
    CHECK(ot_scene_create_node(context, &session, OT_SCENE_ROOT, 1, &root));

    /* ============ HEADER (cyan) ============ */
    CHECK(ot_scene_create_node(context, &session, OT_SCENE_BOX, 2, &header_box));
    CHECK(ot_scene_set_paint(context, &header_box, &(ot_scene_paint_options){
        RECORD(ot_scene_paint_options),
        .opacity = 1, .border_sides = 15, .border_style = 0,
        .border_color = {0, 180, 216, 255},
    }));
    CHECK(ot_scene_move_node(context, &header_box, &root, 0));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 3, &title));
    CHECK(ot_scene_move_node(context, &title, &header_box, 0));
    CHECK(set_text(context, &title, "=== WEATHER CLI ==="));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 4, &subtitle));
    CHECK(ot_scene_move_node(context, &subtitle, &header_box, 1));
    CHECK(set_text(context, &subtitle, "Live weather for any city"));

    /* ============ CARD (white) ============ */
    CHECK(ot_scene_create_node(context, &session, OT_SCENE_BOX, 5, &card_box));
    CHECK(ot_scene_set_paint(context, &card_box, &(ot_scene_paint_options){
        RECORD(ot_scene_paint_options),
        .opacity = 1, .border_sides = 15, .border_style = 0,
        .border_color = {220, 220, 220, 255},
    }));
    CHECK(ot_scene_move_node(context, &card_box, &root, 1));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 6, &city_text));
    CHECK(ot_scene_move_node(context, &city_text, &card_box, 0));
    CHECK(set_text(context, &city_text, city[0] ? city : "City:      --"));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 7, &temp_text));
    CHECK(ot_scene_move_node(context, &temp_text, &card_box, 1));
    CHECK(set_text(context, &temp_text, "Temp:      -- C"));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 8, &feels_text));
    CHECK(ot_scene_move_node(context, &feels_text, &card_box, 2));
    CHECK(set_text(context, &feels_text, "Feels like: -- C"));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 9, &humidity_text));
    CHECK(ot_scene_move_node(context, &humidity_text, &card_box, 3));
    CHECK(set_text(context, &humidity_text, "Humidity:  --%"));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 10, &wind_text));
    CHECK(ot_scene_move_node(context, &wind_text, &card_box, 4));
    CHECK(set_text(context, &wind_text, "Wind:      -- km/h"));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 11, &desc_text));
    CHECK(ot_scene_move_node(context, &desc_text, &card_box, 5));
    CHECK(set_text(context, &desc_text, "Condition: type a city above"));

    /* ============ INPUT (green) ============ */
    CHECK(ot_scene_create_node(context, &session, OT_SCENE_BOX, 12, &input_box));
    CHECK(ot_scene_set_paint(context, &input_box, &(ot_scene_paint_options){
        RECORD(ot_scene_paint_options),
        .opacity = 1, .border_sides = 15, .border_style = 0,
        .border_color = {0, 200, 120, 255},
    }));
    CHECK(ot_scene_move_node(context, &input_box, &root, 2));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 13, &input_line));
    CHECK(ot_scene_move_node(context, &input_line, &input_box, 0));
    CHECK(set_text(context, &input_line, "Type a city and press Enter   |   r = refresh   q = quit"));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 14, &hint_line));
    CHECK(ot_scene_move_node(context, &hint_line, &input_box, 1));
    CHECK(set_text(context, &hint_line, "Ready"));

    if (!present(context, &session)) goto cleanup;

    /* If initial city provided, fetch it now */
    if (city[0] != '\0') {
        WeatherData *w = fetch_weather(city, api_key);
        if (w) {
            char buf[128];
            snprintf(buf, sizeof(buf), "City:      %s", w->city);
            set_text(context, &city_text, buf);
            snprintf(buf, sizeof(buf), "Temp:      %.1f C", w->temp);
            set_text(context, &temp_text, buf);
            snprintf(buf, sizeof(buf), "Feels like: %.1f C", w->feels_like);
            set_text(context, &feels_text, buf);
            snprintf(buf, sizeof(buf), "Humidity:  %d%%", w->humidity);
            set_text(context, &humidity_text, buf);
            snprintf(buf, sizeof(buf), "Wind:      %.1f km/h", w->wind_speed);
            set_text(context, &wind_text, buf);
            snprintf(buf, sizeof(buf), "Condition: %s", w->description);
            set_text(context, &desc_text, buf);
            set_text(context, &hint_line, "Live data OK");
            free(w);
        } else {
            set_text(context, &city_text, "City:      (error)");
            set_text(context, &temp_text, "Temp:      -- C");
            set_text(context, &feels_text, "Feels like: -- C");
            set_text(context, &humidity_text, "Humidity:  --%");
            set_text(context, &wind_text, "Wind:      -- km/h");
            set_text(context, &desc_text, "Condition: check API key / city");
            set_text(context, &hint_line, "Fetch failed X");
        }
        if (!present(context, &session)) goto cleanup;
    }

    for (;;) {
        /* NOTE: We no longer use printf("\n> ") here because raw stdout writes
         * between OpenTUI frames corrupt cursor positioning and full-screen
         * layout. The input prompt is already shown inside the UI. */
        if (!fgets(input_buf, sizeof(input_buf), stdin)) break;

        strip_newline(input_buf);

        if (input_buf[0] == 'q' || input_buf[0] == 'Q') break;

        if (input_buf[0] == '\0' || input_buf[0] == 'r' || input_buf[0] == 'R') {
            if (city[0] == '\0') continue;
            continue;
        }

        strncpy(city, input_buf, sizeof(city) - 1);
        city[sizeof(city) - 1] = '\0';

        WeatherData *w = fetch_weather(city, api_key);
        if (w) {
            char buf[128];
            snprintf(buf, sizeof(buf), "City:      %s", w->city);
            set_text(context, &city_text, buf);
            snprintf(buf, sizeof(buf), "Temp:      %.1f C", w->temp);
            set_text(context, &temp_text, buf);
            snprintf(buf, sizeof(buf), "Feels like: %.1f C", w->feels_like);
            set_text(context, &feels_text, buf);
            snprintf(buf, sizeof(buf), "Humidity:  %d%%", w->humidity);
            set_text(context, &humidity_text, buf);
            snprintf(buf, sizeof(buf), "Wind:      %.1f km/h", w->wind_speed);
            set_text(context, &wind_text, buf);
            snprintf(buf, sizeof(buf), "Condition: %s", w->description);
            set_text(context, &desc_text, buf);
            set_text(context, &hint_line, "Live data OK");
            free(w);
        } else {
            set_text(context, &city_text, "City:      (error)");
            set_text(context, &temp_text, "Temp:      -- C");
            set_text(context, &feels_text, "Feels like: -- C");
            set_text(context, &humidity_text, "Humidity:  --%");
            set_text(context, &wind_text, "Wind:      -- km/h");
            set_text(context, &desc_text, "Condition: check API key / city");
            set_text(context, &hint_line, "Fetch failed X");
        }

        char prompt[256];
        snprintf(prompt, sizeof(prompt), "City: %s   |   r = refresh   q = quit",
                 city[0] ? city : "--");
        set_text(context, &input_line, prompt);

        if (!present(context, &session)) goto cleanup;
    }

    CHECK(ot_session_close(context, &session));
    result = 0;

cleanup:
    if (result != 0 && session.context_id != 0) {
        check("ot_session_cancel", ot_session_cancel(context, &session));
    }
    if (context != NULL && !check("ot_context_destroy", ot_context_destroy(context))) result = 1;
    return result;
}
