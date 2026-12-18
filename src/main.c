#include "morse.h"

#define ANSWER_MS 5000u
#define POLL_MS 20u

enum { SETUP, LISTEN, ANSWER, RESULT, SCORE };
enum { WPM, TONE, LENGTH, TIMER, START };
enum { RIGHT, WRONG, TIMEOUT };

struct quiz {
    char choice[MORSE_CHOICES][MORSE_MAX_LEN + 1];
    uint16_t value[4];           /* WPM, Hz, length, timed flag. */
    uint16_t correct, total;
    uint8_t state, item, selected, answer, result, seconds;
    bool editing;
};

static char *text(char *out, const char *s)
{
    while (*s)
        *out++ = *s++;
    return out;
}

static void draw(const app_api_t *api, const struct quiz *q)
{
    char line[19];
    api->display_clear();
    switch (q->state) {
    case SETUP: {
        static const char *const names[] = {"WPM: ", "Tone: ", "Length: ", "Timer: ", "Start Quiz"};
        api->print_bold("MORSE QUIZ", 0, 127, 0);
        for (unsigned i = 0; i <= START; ++i) {
            line[0] = q->item != i ? ' ' : q->editing ? '*' : '>';
            line[1] = ' ';
            char *p = text(line + 2, names[i]);
            if (i < TIMER) {
                p = api->append_u32(p, q->value[i]);
                if (i == TONE)
                    p = text(p, " Hz");
            } else if (i == TIMER) {
                p = text(p, q->value[i] ? "5 sec" : "Off");
            }
            *p = '\0';
            api->print_bold(line, 0, 0, (uint8_t)(i + 1));
        }
        api->print_tiny(q->editing ? "Arrows: adjust  MENU: done" : "Arrows: select  MENU: open", 4, 50, false, true);
        break;
    }
    case LISTEN:
        api->print_bold("LISTEN...", 0, 127, 2);
        api->print_tiny("EXIT: stop", 4, 50, false, true);
        break;
    case ANSWER:
        if (q->value[TIMER]) {
            char *p = api->append_u32(text(line, "ANSWER: "), q->seconds);
            *text(p, " s") = '\0';
            api->print_bold(line, 0, 127, 0);
        } else {
            api->print_bold("CHOOSE ANSWER", 0, 127, 0);
        }
        for (unsigned i = 0; i < MORSE_CHOICES; ++i) {
            line[0] = q->selected == i ? '>' : ' ';
            line[1] = (char)('1' + i);
            line[2] = ' ';
            *text(line + 3, q->choice[i]) = '\0';
            api->print_bold(line, 0, 0, (uint8_t)(i + 1));
        }
        api->print_tiny(q->value[TIMER] ? "1-4 / MENU: answer" : "1-4 / MENU: answer  *: replay", 4, 50, false, true);
        break;
    case RESULT: {
        static const char *const outcomes[] = {"CORRECT", "WRONG", "TIME'S UP"};
        const char *answer = q->choice[q->answer];
        api->print_bold(outcomes[q->result], 0, 127, 0);
        *text(text(line, "Answer: "), answer) = '\0';
        api->print_bold(line, 0, 0, 2);
        for (unsigned i = 0; answer[i];) {
            char code_line[30];  /* 5 codes of at most 5 marks + 4 spaces + NUL. */
            char *p = code_line;
            const uint8_t y = i ? 41 : 33;
            for (unsigned j = 0; j < 5 && answer[i]; ++j, ++i) {
                if (j)
                    *p++ = ' ';
                p = text(p, morse_code(answer[i]));
            }
            *p = '\0';
            api->print_tiny(code_line, 4, y, false, true);
        }
        api->print_tiny("MENU: next  EXIT: score", 4, 50, false, true);
        break;
    }
    default: {
        api->print_bold("MORSE QUIZ SCORE", 0, 127, 0);
        char *p = api->append_u32(text(line, "Score: "), q->correct);
        *p++ = '/';
        *api->append_u32(p, q->total) = '\0';
        api->print_bold(line, 0, 127, 2);
        *api->append_u32(text(line, "WPM: "), q->value[WPM]) = '\0';
        api->print_bold(line, 0, 127, 4);
        *api->append_u32(text(line, "Length: "), q->value[LENGTH]) = '\0';
        api->print_bold(line, 0, 127, 5);
        api->print_tiny("MENU / EXIT: setup", 4, 50, false, true);
        break;
    }
    }
    api->blit_full();
}

static unsigned step(unsigned n, int change, unsigned min, unsigned max)
{
    const int next = (int)n + change;
    return next < (int)min ? max : next > (int)max ? min : (unsigned)next;
}

static void setup_key(struct quiz *q, uint8_t key, int dir)
{
    if (dir) {
        if (!q->editing) {
            q->item = (uint8_t)step(q->item, dir, 0, START);
        } else {
            static const uint16_t low[] = {5, 300, 1, 0}, high[] = {50, 1000, 10, 1};
            const unsigned i = q->item;
            q->value[i] = (uint16_t)step(q->value[i], i == TONE ? dir * 10 : dir, low[i], high[i]);
        }
    } else if (key == APP_KEY_MENU) {
        if (q->item == START) {
            q->correct = q->total = 0;
            q->answer = MORSE_CHOICES;
            q->state = LISTEN;
        } else {
            q->editing = !q->editing;
        }
    } else if (key == APP_KEY_EXIT) {
        q->editing = false;
    }
}

__attribute__((section(".text.entry"), used))
void app_main(const app_api_t *api)
{
    /* Require only the prefix we use, not the full v7 API table. */
    if (!api || api->abi_major != APP_ABI_MAJOR || api->api_level < 3 ||
        api->api_size < offsetof(app_api_t, append_u32) + sizeof(api->append_u32) ||
        !api->display_clear || !api->print_bold || !api->print_tiny || !api->blit_full ||
        !api->get_key || !api->delay_ms || !api->nav_dir || !api->backlight_on ||
        !api->backlight_update || !api->ticks_ms || !api->cycles_48mhz || !api->rand32 ||
        !api->append_u32 || !api->audio_path || !api->prepare_tone || !api->bk_write ||
        !api->set_af || !api->tones_off_rx)
        return;

    struct quiz q;
    q.value[WPM] = 20;
    q.value[TONE] = 700;
    q.value[LENGTH] = 5;
    q.value[TIMER] = 0;
    q.state = SETUP;
    q.item = WPM;
    q.editing = false;
    uint32_t answer_start = 0;
    bool dirty = true;
    uint8_t previous = api->get_key();
    api->backlight_on();
    for (;;) {
        if (q.state == LISTEN) {
            if (q.answer >= MORSE_CHOICES) {
                q.answer = morse_make_question(q.choice, (uint8_t)q.value[LENGTH], api->rand32);
                q.selected = 0;
            }
            draw(api, &q);
            const bool played = morse_play(api, q.choice[q.answer], (uint8_t)q.value[WPM], q.value[TONE]);
            previous = api->get_key();  /* A held key during playback cannot answer. */
            q.state = played ? ANSWER : SCORE;
            q.seconds = 5;
            draw(api, &q);
            answer_start = api->ticks_ms();
            dirty = false;
        } else if (dirty) {
            draw(api, &q);
            dirty = false;
        }

        const uint8_t key = api->get_key();
        const bool pressed = key != previous && key != APP_KEY_INVALID;
        previous = key;
        if (q.state == ANSWER && q.value[TIMER]) {
            const uint32_t age = api->ticks_ms() - answer_start;
            if (age >= ANSWER_MS) {
                ++q.total;
                q.result = TIMEOUT;
                q.state = RESULT;
                dirty = true;
                continue;  /* Do not accept a key at or after the deadline. */
            }
            const uint8_t secs = (uint8_t)(5u - age / 1000u);
            dirty = secs != q.seconds;
            q.seconds = secs;
        }

        if (pressed) {
            const int dir = api->nav_dir(key);
            dirty = true;
            api->backlight_on();
            if (q.state == SETUP) {
                if (key == APP_KEY_EXIT && !q.editing)
                    return;
                setup_key(&q, key, dir);
            } else if (q.state == ANSWER) {
                if (key == APP_KEY_EXIT) {
                    q.state = SCORE;
                } else if (dir) {
                    q.selected = (uint8_t)((q.selected + dir) & 3u);
                } else if (key == APP_KEY_STAR && !q.value[TIMER]) {
                    q.state = LISTEN;
                } else if (key == APP_KEY_MENU || (key >= APP_KEY_1 && key <= APP_KEY_4)) {
                    const unsigned choice = key == APP_KEY_MENU ? q.selected : key - APP_KEY_1;
                    const bool right = choice == q.answer;
                    ++q.total;
                    q.correct += right;
                    q.result = right ? RIGHT : WRONG;
                    q.state = RESULT;
                }
            } else if (q.state == RESULT) {
                if (key == APP_KEY_EXIT || (key == APP_KEY_MENU && q.total == UINT16_MAX)) {
                    q.state = SCORE;
                } else if (key == APP_KEY_MENU) {
                    q.answer = MORSE_CHOICES;
                    q.state = LISTEN;
                }
            } else if (key == APP_KEY_MENU || key == APP_KEY_EXIT) {
                q.item = START;
                q.state = SETUP;
            }
        }
        api->backlight_update();
        api->delay_ms(POLL_MS);
    }
}
