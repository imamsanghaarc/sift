#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tui.h"
#include "weather.h"
#include "utils.h"
#include "opentui.h"

#define RECORD(type) .struct_size = sizeof(type), .abi_version = OT_CONTEXT_ABI_VERSION
#define CHECK(call) do { if (!check(#call, (call))) goto cleanup; } while (0)

static int check(const char *operation, ot_status status) {
    if (status == OT_OK) return 1;
    fprintf(stderr, "%s returned %" PRId32 "\n", operation, status);
    return 0;
}

static ot_status submit_frame(ot_context *context, const ot_handle *session, uint32_t *outcome) {
    const uint16_t background[4] = {0, 0, 0, 255};
    ot_scene_frame_request frame = {0};
    frame.struct_size = sizeof(frame);
    frame.abi_version = OT_CONTEXT_ABI_VERSION;
    ot_status status = ot_scene_paint(context, session, background, 0, 0, &frame);
    if (status != OT_OK) return status;
    return ot_scene_frame_commit(context, session, &frame, 0, outcome);
}

static int present(ot_context *context, const ot_handle *session) {
    /* Clear the screen so prompts from earlier iterations do not pile up
     * below the OpenTUI frame. */
    printf("\x1b[2J\x1b[H");
    fflush(stdout);

    uint32_t outcome = 0;
    ot_status st = submit_frame(context, session, &outcome);
    if (st != OT_OK) {
        fprintf(stderr, "submit_frame failed\n");
        return 0;
    }
    uint32_t written = 0;
    st = ot_session_drain_stdout(context, session, 65536, &written);
    if (st != OT_OK) {
        fprintf(stderr, "ot_session_drain_stdout failed\n");
        return 0;
    }
    return 1;
}

static int show_weather(ot_context *context, const ot_handle *session,
                        const ot_handle *label, const WeatherData *w) {
    const char *text = format_weather_text(w);
    ot_status st = ot_scene_set_text(context, label, (const uint8_t *)text,
                                     (uint32_t)strlen(text));
    if (st != OT_OK) {
        fprintf(stderr, "ot_scene_set_text failed\n");
        return 0;
    }
    return present(context, session);
}

static void strip_newline(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = '\0';
}

int tui_run(const char *api_key, const char *initial_city) {
    int result = 1;
    int shown = 0;
    ot_context *context = NULL;
    ot_handle session = {0}, root = {0}, box = {0}, label = {0};
    char city[64];

    strncpy(city, initial_city, sizeof(city) - 1);
    city[sizeof(city) - 1] = '\0';

    const ot_context_options owner = {
        RECORD(ot_context_options), .object_capacity = 8, .render_cells_max = 1920,
    };
    const ot_session_options output = {
        RECORD(ot_session_options), .chunk_size = 4096, .span_capacity = 2, .max_bytes = 8192,
    };
    const ot_session_renderer_options renderer = {
        RECORD(ot_session_renderer_options), .width = 80, .height = 24, .remote = 1,
    };

    CHECK(ot_context_create(&owner, &context));
    CHECK(ot_session_create(context, &output, &session));
    CHECK(ot_session_attach_renderer(context, &session, &renderer));

    CHECK(ot_scene_create_node(context, &session, OT_SCENE_ROOT, 1, &root));
    CHECK(ot_scene_create_node(context, &session, OT_SCENE_BOX, 2, &box));
    CHECK(ot_scene_create_node(context, &session, OT_SCENE_TEXT, 3, &label));

    const ot_scene_paint_options paint = {
        RECORD(ot_scene_paint_options),
        .opacity = 1, .border_sides = 15, .border_style = 0,
        .border_color = {255, 255, 255, 255},
    };
    CHECK(ot_scene_set_paint(context, &box, &paint));
    CHECK(ot_scene_move_node(context, &box, &root, 0));
    CHECK(ot_scene_move_node(context, &label, &box, 0));

    for (;;) {
        /* On the very first iteration, if no city was provided, open the UI
         * with a blank card so the user can type a city and press Enter. */
        if (city[0] == '\0' && !shown) {
            WeatherData blank = {0};
            snprintf(blank.city, sizeof(blank.city), "Weather CLI");
            snprintf(blank.description, sizeof(blank.description),
                     "Type a city and press Enter");
            if (!show_weather(context, &session, &label, &blank)) goto cleanup;
            shown = 1;
        } else {
            WeatherData *w = fetch_weather(city, api_key);
            if (!w) {
                fprintf(stderr, "failed to fetch weather for %s\n", city);
                if (!shown) goto cleanup;
            } else {
                if (!show_weather(context, &session, &label, w)) {
                    free(w);
                    goto cleanup;
                }
                free(w);
                shown = 1;
            }
        }

        char line[128];
        printf("\nCity [%s] (type name + Enter, 'r' refresh, 'q' quit): ", city);
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        strip_newline(line);
        if (line[0] == 'q' || line[0] == 'Q') break;
        if (line[0] == '\0' || line[0] == 'r' || line[0] == 'R') continue;
        strncpy(city, line, sizeof(city) - 1);
        city[sizeof(city) - 1] = '\0';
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
