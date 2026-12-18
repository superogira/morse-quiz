#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "app_api.h"

void app_main(const app_api_t *api);

enum { UNT, BEFORE, EXACT, LATE, CANCEL, BOUNDS };
static unsigned scenario, step, result_frames, listen_frames, marks;
static uint32_t ms, answer_at;
static bool release, stopped, answer_seen, audio;
static char lcd[7][19];

static void noop(void) {}
static void clear(void) { memset(lcd, 0, sizeof lcd); }
static void delay(uint32_t n) { ms += n; }
static uint32_t clock_ms(void) { return ms; }
static uint32_t cycles(void) { return ms * 48000u; }
static uint32_t random_zero(void) { return 0; }
static int8_t nav(uint8_t k) { return k == APP_KEY_UP ? 1 : k == APP_KEY_DOWN ? -1 : 0; }
static char *decimal(char *s, uint32_t v) { return s + sprintf(s, "%u", v); }
static void route(bool on) { audio = on; }
static void reg(uint8_t addr, uint16_t value) { if (addr == 0x71 && value) { assert(audio); ++marks; } }
static void af(uint8_t mode) { assert(mode == 0 || mode == 2); }

static void bold(const char *s, uint8_t x, uint8_t end, uint8_t row)
{
    assert(row < 7 && x + 7 * strlen(s) <= (end ? end + 1u : 128u));
    strcpy(lcd[row], s);
}

static void tiny(const char *s, uint8_t x, uint8_t y, bool status, bool fill)
{
    assert(!status && fill && x + 4 * strlen(s) <= 128 && y + 6 <= 56);
}

static void blit(void)
{
    assert(!audio);
    if (!strcmp(lcd[2], "LISTEN..."))
        ++listen_frames;
    if ((!strncmp(lcd[0], "ANSWER:", 7) || !strcmp(lcd[0], "CHOOSE ANSWER")) && !answer_seen) {
        answer_seen = true;
        answer_at = ms;
        assert(!strcmp(lcd[1], ">1 AAAAA"));
        assert(strcmp(lcd[1] + 3, lcd[2] + 3));
    }
    if (!strcmp(lcd[0], "CORRECT") || !strcmp(lcd[0], "WRONG") || !strcmp(lcd[0], "TIME'S UP")) {
        ++result_frames;
        assert(!strcmp(lcd[2], "Answer: AAAAA"));
        assert(!strcmp(lcd[0], scenario == BEFORE || (scenario == UNT && result_frames == 1) ? "CORRECT" :
                              scenario == UNT ? "WRONG" : "TIME'S UP"));
    }
}

static uint8_t key(void)
{
    assert(++step < 70000u);
    if (step <= 2) return APP_KEY_MENU;  /* Ignore the launcher key. */
    if (step == 3) return APP_KEY_INVALID;
    if (release) { release = false; return APP_KEY_INVALID; }
    if (!strcmp(lcd[2], "LISTEN..."))
        return scenario == CANCEL && marks ? APP_KEY_EXIT : APP_KEY_INVALID;
    uint8_t k = APP_KEY_INVALID;
    if (!strcmp(lcd[0], "MORSE QUIZ")) {
        if (stopped) k = APP_KEY_EXIT;
        else if (scenario == BOUNDS) {
            const unsigned i = (step - 4) / 2;
            if (i == 0) k = APP_KEY_MENU;
            else if (i <= 16) {
                if (i == 16) assert(!strcmp(lcd[1], "* WPM: 5"));
                k = APP_KEY_DOWN;
            }
            else if (i == 17) { assert(strstr(lcd[1], "50")); k = APP_KEY_MENU; }
            else if (i == 18) k = APP_KEY_UP;
            else if (i == 19) k = APP_KEY_MENU;
            else if (i <= 60) k = APP_KEY_DOWN;
            else if (i == 61) { assert(strstr(lcd[2], "1000 Hz")); k = APP_KEY_MENU; }
            else if (i == 62) k = APP_KEY_UP;
            else if (i == 63) k = APP_KEY_MENU;
            else if (i <= 68) k = APP_KEY_DOWN;
            else if (i == 69) { assert(strstr(lcd[3], "10")); k = APP_KEY_MENU; }
            else k = APP_KEY_EXIT;
        } else if (scenario == UNT || scenario == CANCEL) {
            k = lcd[5][0] == '>' ? APP_KEY_MENU : APP_KEY_DOWN;
        } else if (lcd[4][0] == '*') {
            k = strstr(lcd[4], "Off") ? APP_KEY_UP : APP_KEY_MENU;
        } else if (lcd[4][0] == '>' && strstr(lcd[4], "Off")) {
            k = APP_KEY_MENU;
        } else {
            k = lcd[5][0] == '>' ? APP_KEY_MENU : APP_KEY_UP;
        }
    } else if (!strcmp(lcd[0], "MORSE QUIZ SCORE")) {
        const char *want = scenario == UNT ? "Score: 1/2" : scenario == BEFORE ? "Score: 1/1" :
                           scenario == CANCEL ? "Score: 0/0" : "Score: 0/1";
        assert(!strcmp(lcd[2], want));
        assert(!strcmp(lcd[4], "WPM: 20"));
        assert(!strcmp(lcd[5], "Length: 5"));
        stopped = true;
        k = APP_KEY_EXIT;
    } else if (!strcmp(lcd[0], "CHOOSE ANSWER")) {
        if (listen_frames == 1) k = APP_KEY_STAR;
        else k = result_frames ? APP_KEY_2 : APP_KEY_1;
    } else if (!strncmp(lcd[0], "ANSWER:", 7)) {
        const uint32_t age = ms - answer_at;
        if (age >= (scenario == BEFORE ? 4980u : scenario == EXACT ? 5000u : 5020u))
            k = APP_KEY_1;
    } else if (result_frames) {
        k = scenario == UNT && result_frames == 1 ? APP_KEY_MENU : APP_KEY_EXIT;
    }
    release = k != APP_KEY_INVALID;
    return k;
}

int main(void)
{
    app_api_t api = {
        .abi_major = APP_ABI_MAJOR, .api_level = 3, .api_size = sizeof(app_api_t),
        .display_clear = clear, .print_bold = bold, .print_tiny = tiny, .blit_full = blit,
        .get_key = key, .delay_ms = delay, .nav_dir = nav, .backlight_on = noop,
        .backlight_update = noop, .ticks_ms = clock_ms, .cycles_48mhz = cycles,
        .rand32 = random_zero, .append_u32 = decimal, .audio_path = route,
        .prepare_tone = noop, .bk_write = reg, .set_af = af, .tones_off_rx = noop,
    };
    api.api_size = 4;
    app_main(&api);
    assert(!step && !marks);
    api.api_size = sizeof(app_api_t);
    for (scenario = UNT; scenario <= BOUNDS; ++scenario) {
        step = result_frames = listen_frames = marks = 0;
        release = stopped = answer_seen = false;
        ms = UINT32_MAX - 3000u;
        app_main(&api);
        assert(!audio);
        if (scenario == BOUNDS) assert(!marks && !listen_frames);
        else {
            const unsigned expected_listens = scenario == UNT ? 3u : 1u;
            if (!stopped || !marks || listen_frames != expected_listens)
                fprintf(stderr, "scenario %u: stopped=%d marks=%u listen=%u results=%u step=%u state=%s\n",
                        scenario, stopped, marks, listen_frames, result_frames, step, lcd[0]);
            assert(stopped && marks && listen_frames == expected_listens);
        }
    }
    puts("Quiz UI: setup bounds, replay, score, cancellation and deadline passed");
    return 0;
}
