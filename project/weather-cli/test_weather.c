#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "weather.h"
#include "utils.h"
#include "json.h"

/* Test counters */
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) printf("  TEST: %s ... ", name)
#define PASS() do { printf("PASS\n"); tests_passed++; } while (0)
#define FAIL(msg) do { printf("FAIL: %s\n", msg); tests_failed++; } while (0)
#define ASSERT(cond, msg) do { if (!(cond)) { FAIL(msg); return; } } while (0)

void test_parse_valid_json(void) {
    TEST("parse_valid_json");
    const char *json =
        "{\"coord\":{\"lon\":-0.1257,\"lat\":51.5085},"
        "\"weather\":[{\"id\":800,\"main\":\"Clear\",\"description\":\"clear sky\",\"icon\":\"01d\"}],"
        "\"main\":{\"temp\":7.53,\"feels_like\":4.36,\"humidity\":71},"
        "\"wind\":{\"speed\":4.63,\"deg\":250},"
        "\"name\":\"London\",\"cod\":200}";
    WeatherData *w = parse_weather(json, "London");
    ASSERT(w != NULL, "parse_weather returned NULL");
    ASSERT(strcmp(w->city, "London") == 0, "city mismatch");
    ASSERT(w->temp >= 7.5 && w->temp <= 7.6, "temp mismatch");
    ASSERT(w->feels_like >= 4.3 && w->feels_like <= 4.4, "feels_like mismatch");
    ASSERT(w->humidity == 71, "humidity mismatch");
    ASSERT(w->wind_speed >= 16.6 && w->wind_speed <= 16.7, "wind_speed mismatch (m/s to km/h)");
    ASSERT(strcmp(w->description, "clear sky") == 0, "description mismatch");
    free(w);
    PASS();
}

void test_parse_error_401(void) {
    TEST("parse_error_401");
    const char *json = "{\"cod\":401,\"message\":\"Invalid API key\"}";
    WeatherData *w = parse_weather(json, "London");
    ASSERT(w == NULL, "parse_weather should reject cod=401");
    PASS();
}

void test_parse_error_404_string(void) {
    TEST("parse_error_404_string");
    const char *json = "{\"cod\":\"404\",\"message\":\"city not found\"}";
    WeatherData *w = parse_weather(json, "London");
    ASSERT(w == NULL, "parse_weather should reject cod=404 string");
    PASS();
}

void test_parse_missing_temp(void) {
    TEST("parse_missing_temp");
    const char *json = "{\"cod\":200,\"main\":{\"humidity\":71}}";
    WeatherData *w = parse_weather(json, "London");
    ASSERT(w == NULL, "parse_weather should reject missing temp");
    PASS();
}

void test_parse_invalid_json(void) {
    TEST("parse_invalid_json");
    const char *json = "not valid json{{{";
    WeatherData *w = parse_weather(json, "London");
    ASSERT(w == NULL, "parse_weather should reject invalid JSON");
    PASS();
}

void test_parse_empty_json(void) {
    TEST("parse_empty_json");
    const char *json = "";
    WeatherData *w = parse_weather(json, "London");
    ASSERT(w == NULL, "parse_weather should reject empty JSON");
    PASS();
}

void test_parse_null_json(void) {
    TEST("parse_null_json");
    WeatherData *w = parse_weather(NULL, "London");
    ASSERT(w == NULL, "parse_weather should reject NULL JSON");
    PASS();
}

void test_format_weather_text(void) {
    TEST("format_weather_text");
    WeatherData w;
    memset(&w, 0, sizeof(w));
    strcpy(w.city, "London");
    w.temp = 7.5;
    w.feels_like = 4.4;
    w.humidity = 71;
    w.wind_speed = 16.7;
    strcpy(w.description, "clear sky");

    const char *text = format_weather_text(&w);
    ASSERT(text != NULL, "format_weather_text returned NULL");
    ASSERT(strstr(text, "London") != NULL, "city missing from text");
    ASSERT(strstr(text, "7.5") != NULL, "temp missing from text");
    ASSERT(strstr(text, "4.4") != NULL, "feels_like missing from text");
    ASSERT(strstr(text, "71") != NULL, "humidity missing from text");
    ASSERT(strstr(text, "16.7") != NULL, "wind missing from text");
    ASSERT(strstr(text, "clear sky") != NULL, "description missing from text");
    PASS();
}

void test_parse_cod_200_string(void) {
    TEST("parse_cod_200_string");
    const char *json =
        "{\"cod\":\"200\","
        "\"weather\":[{\"description\":\"clear sky\"}],"
        "\"main\":{\"temp\":10.0,\"feels_like\":8.0,\"humidity\":60},"
        "\"wind\":{\"speed\":2.0}}";
    WeatherData *w = parse_weather(json, "Paris");
    ASSERT(w != NULL, "parse_weather should accept cod=\"200\" string");
    ASSERT(strcmp(w->city, "Paris") == 0, "city mismatch");
    ASSERT(w->temp == 10.0, "temp mismatch");
    free(w);
    PASS();
}

void test_parse_no_weather_array(void) {
    TEST("parse_no_weather_array");
    const char *json =
        "{\"cod\":200,"
        "\"main\":{\"temp\":10.0,\"feels_like\":8.0,\"humidity\":60},"
        "\"wind\":{\"speed\":2.0}}";
    WeatherData *w = parse_weather(json, "Paris");
    ASSERT(w != NULL, "parse_weather should accept missing weather array");
    ASSERT(strcmp(w->description, "") == 0, "description should be empty");
    free(w);
    PASS();
}

void test_parse_no_wind(void) {
    TEST("parse_no_wind");
    const char *json =
        "{\"cod\":200,"
        "\"weather\":[{\"description\":\"clear sky\"}],"
        "\"main\":{\"temp\":10.0,\"feels_like\":8.0,\"humidity\":60}}";
    WeatherData *w = parse_weather(json, "Paris");
    ASSERT(w != NULL, "parse_weather should accept missing wind");
    ASSERT(w->wind_speed == 0.0, "wind_speed should be 0");
    free(w);
    PASS();
}

int main(void) {
    printf("=== Weather CLI Unit Tests ===\n\n");

    test_parse_valid_json();
    test_parse_error_401();
    test_parse_error_404_string();
    test_parse_missing_temp();
    test_parse_invalid_json();
    test_parse_empty_json();
    test_parse_null_json();
    test_format_weather_text();
    test_parse_cod_200_string();
    test_parse_no_weather_array();
    test_parse_no_wind();

    printf("\n=== Results ===\n");
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);

    if (tests_failed > 0) {
        printf("SOME TESTS FAILED\n");
        return 1;
    }
    printf("ALL TESTS PASSED\n");
    return 0;
}
