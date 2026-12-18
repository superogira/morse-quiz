#include "morse.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char test_case[96];

#define CHECK(condition) do {                                         \
    if (!(condition)) {                                               \
        fprintf(stderr, "%s:%d (%s): %s\n", __FILE__, __LINE__,          \
                test_case, #condition);                               \
        exit(EXIT_FAILURE);                                           \
    }                                                                 \
} while (0)

static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

static void test_codes(void)
{
    static const char *const expected[] = {
        ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..",
        ".---", "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.",
        "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--..",
        "-----", ".----", "..---", "...--", "....-", ".....", "-....",
        "--...", "---..", "----.",
    };
    _Static_assert(sizeof alphabet - 1 == MORSE_COUNT, "alphabet size");
    _Static_assert(sizeof expected / sizeof expected[0] == MORSE_COUNT,
                   "one reference code per character");
    for (unsigned i = 0; i < MORSE_COUNT; ++i) {
        snprintf(test_case, sizeof test_case, "code for %c", alphabet[i]);
        CHECK(strcmp(morse_code(alphabet[i]), expected[i]) == 0);
    }
    snprintf(test_case, sizeof test_case, "unsupported characters");
    CHECK(strcmp(morse_code('\0'), "") == 0);
    CHECK(strcmp(morse_code('a'), "") == 0);
    CHECK(strcmp(morse_code('?'), "") == 0);
}

static uint32_t rng_state;
static unsigned draws;

static uint32_t seeded_random(void)
{
    CHECK(++draws <= 64);
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static uint32_t stuck_random(void)
{
    /* Fail promptly if a regression retries collisions indefinitely. */
    CHECK(++draws <= 64);
    return rng_state;
}

static void check_question(uint8_t length, uint32_t (*random_source)(void))
{
    char choices[MORSE_CHOICES][MORSE_MAX_LEN + 1];
    memset(choices, '?', sizeof choices);
    draws = 0;
    const uint8_t correct = morse_make_question(choices, length, random_source);
    CHECK(correct < MORSE_CHOICES);
    for (unsigned row = 0; row < MORSE_CHOICES; ++row) {
        CHECK(choices[row][length] == '\0');
        for (unsigned pos = 0; pos < length; ++pos)
            CHECK(memchr(alphabet, choices[row][pos], sizeof alphabet - 1) != NULL);
        for (unsigned other = 0; other < row; ++other)
            CHECK(strcmp(choices[row], choices[other]) != 0);
    }
}

static void test_questions(void)
{
    static const uint32_t seeds[] = {1u, 0x12345678u, 0xdeadbeefu, UINT32_MAX};
    for (unsigned length = 1; length <= MORSE_MAX_LEN; ++length) {
        for (unsigned seed = 0; seed < sizeof seeds / sizeof seeds[0]; ++seed) {
            rng_state = seeds[seed];
            for (unsigned sample = 0; sample < 64; ++sample) {
                snprintf(test_case, sizeof test_case, "length %u, seed #%u, sample %u",
                         length, seed, sample);
                check_question((uint8_t)length, seeded_random);
            }
        }
        /* Every alphabet offset, including the last one (pool wrap). */
        for (unsigned value = 0; value < MORSE_COUNT; ++value) {
            snprintf(test_case, sizeof test_case, "length %u, RNG stuck at %u",
                     length, value);
            rng_state = value;
            check_question((uint8_t)length, stuck_random);
        }
        snprintf(test_case, sizeof test_case, "length %u, RNG stuck at UINT32_MAX", length);
        rng_state = UINT32_MAX;
        check_question((uint8_t)length, stuck_random);
    }
}

enum event_kind { AUDIO_PATH, PREPARE, WRITE, SET_AF, DELAY, TONES_OFF, EXIT_KEY };

struct event {
    enum event_kind kind;
    unsigned at_ms;
    unsigned arg1;
    unsigned arg2;
};

static struct event trace[32];
static unsigned trace_size, trace_pos;
static unsigned now_ms, exit_at_ms, poll_calls;
static uint32_t start_cycles;

static void record(enum event_kind kind, unsigned arg1, unsigned arg2)
{
    CHECK(trace_size < sizeof trace / sizeof trace[0]);
    trace[trace_size++] = (struct event){kind, now_ms, arg1, arg2};
}

static void mock_audio_path(bool on) { record(AUDIO_PATH, on, 0); }
static void mock_prepare_tone(void) { record(PREPARE, 0, 0); }
static void mock_bk_write(uint8_t reg, uint16_t value) { record(WRITE, reg, value); }
static void mock_set_af(uint8_t mode) { record(SET_AF, mode, 0); }
static void mock_tones_off_rx(void) { record(TONES_OFF, 0, 0); }

static void mock_delay_ms(uint32_t ms)
{
    if (now_ms == 0 || ms != 1)
        record(DELAY, ms, 0);
    CHECK(ms <= 5000u - now_ms);
    now_ms += ms;
}

static uint32_t mock_cycles(void)
{
    CHECK(++poll_calls < 20000);
    return start_cycles + now_ms * UINT32_C(48000);
}

static uint8_t mock_key(void)
{
    CHECK(++poll_calls < 20000);
    if (now_ms < exit_at_ms)
        return APP_KEY_INVALID;
    record(EXIT_KEY, 0, 0);
    return APP_KEY_EXIT;
}

static _Noreturn void unexpected_api(void)
{
    fprintf(stderr, "%s: playback called a non-local tone or TX API\n", test_case);
    exit(EXIT_FAILURE);
}

static void unexpected_burst(uint16_t hz, uint16_t ms)
{
    (void)hz;
    (void)ms;
    unexpected_api();
}

static void unexpected_hz(uint16_t hz) { (void)hz; unexpected_api(); }
static void unexpected_switch(bool on) { (void)on; unexpected_api(); }
static uint8_t unexpected_tx_state(void) { unexpected_api(); }
static uint32_t unexpected_tx_freq(void) { unexpected_api(); }
static uint8_t unexpected_tx_power(uint8_t level) { (void)level; unexpected_api(); }

static const app_api_t api = {
    .audio_path = mock_audio_path,
    .prepare_tone = mock_prepare_tone,
    .bk_write = mock_bk_write,
    .set_af = mock_set_af,
    .delay_ms = mock_delay_ms,
    .tones_off_rx = mock_tones_off_rx,
    .get_key = mock_key,
    .cycles_48mhz = mock_cycles,
    .play_tone = unexpected_burst,
    .play_tone_raw = unexpected_burst,
    .tx_state = unexpected_tx_state,
    .tx_set_params = unexpected_api,
    .tx_tone = unexpected_hz,
    .tx_mute = unexpected_switch,
    .tx_end = unexpected_api,
    .tx_carrier = unexpected_switch,
    .tx_freq = unexpected_tx_freq,
    .tx_prepare = unexpected_api,
    .tx_power = unexpected_tx_power,
};

static void reset_mock(uint32_t cycles, unsigned abort_ms)
{
    trace_size = trace_pos = now_ms = poll_calls = 0;
    start_cycles = cycles;
    exit_at_ms = abort_ms;
}

static void expect(enum event_kind kind, unsigned at_ms, unsigned arg1, unsigned arg2)
{
    static const char *const names[] = {
        "audio_path", "prepare_tone", "bk_write", "set_af", "delay_ms",
        "tones_off_rx", "EXIT key",
    };
    CHECK(trace_pos < trace_size);
    const struct event got = trace[trace_pos++];
    if (got.kind != kind || got.at_ms != at_ms || got.arg1 != arg1 || got.arg2 != arg2) {
        fprintf(stderr, "%s: event %u: expected %s(%#x, %#x) at %u ms, "
                        "got %s(%#x, %#x) at %u ms\n",
                test_case, trace_pos, names[kind], arg1, arg2, at_ms,
                names[got.kind], got.arg1, got.arg2, got.at_ms);
        exit(EXIT_FAILURE);
    }
}

/* 700 Hz corresponds to BK4819 tone word 7227. */
enum { TONE_HZ = 700, TONE_WORD = 7227, FIRST_MARK_MS = 80 };

static void expect_setup(void)
{
    expect(AUDIO_PATH, 0, 0, 0);
    expect(PREPARE, 0, 0, 0);
    expect(WRITE, 0, 0x70, 0x9c00);
    expect(WRITE, 0, 0x71, 0);
    expect(SET_AF, 0, 2, 0); /* Local alarm AF. */
    expect(DELAY, 0, 20, 0);
    expect(AUDIO_PATH, 20, 1, 0);
}

static void expect_cleanup(unsigned at_ms)
{
    expect(AUDIO_PATH, at_ms, 0, 0);
    expect(WRITE, at_ms, 0x70, 0);
    expect(SET_AF, at_ms, APP_AF_MUTE, 0);
    expect(TONES_OFF, at_ms, 0, 0);
    CHECK(trace_pos == trace_size);
    CHECK(now_ms == at_ms);
}

static void test_playback(uint8_t wpm, uint32_t cycles, const char *clock_case)
{
    snprintf(test_case, sizeof test_case, "playback at %u WPM (%s)", (unsigned)wpm, clock_case);
    reset_mock(cycles, 5001);
    CHECK(morse_play(&api, "AE", wpm, TONE_HZ));

    /* Each interval of 1200 ms/WPM (dit) or 3600 ms/WPM (dah/letter
     * gap) is separately rounded up to a 1 ms polling tick. */
    const unsigned dit = (1200u + wpm - 1u) / wpm;
    const unsigned dah = (3600u + wpm - 1u) / wpm;
    unsigned at_ms = FIRST_MARK_MS;
    expect_setup();
    expect(WRITE, at_ms, 0x71, TONE_WORD); /* A: dot */
    at_ms += dit;
    expect(WRITE, at_ms, 0x71, 0);
    at_ms += dit;
    expect(WRITE, at_ms, 0x71, TONE_WORD); /* A: dash */
    at_ms += dah;
    expect(WRITE, at_ms, 0x71, 0);
    at_ms += dah;
    expect(WRITE, at_ms, 0x71, TONE_WORD); /* E: dot */
    at_ms += dit;
    expect(WRITE, at_ms, 0x71, 0);
    expect_cleanup(at_ms); /* No post-character silence. */
}

static void test_abort(bool during_mark)
{
    snprintf(test_case, sizeof test_case, "EXIT during %s", during_mark ? "mark" : "silence");
    /* At 20 WPM, the first dit and its gap each take 60 ms. */
    const unsigned exit_ms = FIRST_MARK_MS + (during_mark ? 30u : 90u);
    reset_mock(0, exit_ms);
    CHECK(!morse_play(&api, "AE", 20, TONE_HZ));
    expect_setup();
    expect(WRITE, FIRST_MARK_MS, 0x71, TONE_WORD);
    if (!during_mark)
        expect(WRITE, FIRST_MARK_MS + 60u, 0x71, 0);
    expect(EXIT_KEY, exit_ms, 0, 0);
    if (during_mark)
        expect(WRITE, exit_ms, 0x71, 0);
    expect_cleanup(exit_ms);
}

static void test_abort_before_first_mark(void)
{
    snprintf(test_case, sizeof test_case, "EXIT during speaker settling");
    reset_mock(0, 50u);
    CHECK(!morse_play(&api, "AE", 20, TONE_HZ));
    expect_setup();
    expect(EXIT_KEY, 50, 0, 0);
    expect_cleanup(50);
}

int main(void)
{
    test_codes();
    test_questions();
    for (unsigned wpm = 5; wpm <= 50; ++wpm)
        test_playback((uint8_t)wpm, 0, "no wrap");
    test_playback(20, UINT32_MAX - 50u * 48000u, "wrap during speaker settling");
    test_playback(20, UINT32_MAX - 110u * 48000u, "wrap in mark");
    test_playback(20, UINT32_MAX - 170u * 48000u, "wrap in silence");
    test_abort_before_first_mark();
    test_abort(true);
    test_abort(false);
    puts("Morse host tests passed");
    return EXIT_SUCCESS;
}
