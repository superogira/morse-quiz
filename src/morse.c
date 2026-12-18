#include "morse.h"

static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
static const char codes[MORSE_COUNT][6] = {
    ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---",
    "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-",
    "..-", "...-", ".--", "-..-", "-.--", "--..",
    "-----", ".----", "..---", "...--", "....-", ".....", "-....", "--...", "---..", "----.",
};

static unsigned index_of(char ch)
{
    return ch >= 'A' && ch <= 'Z' ? (unsigned)(ch - 'A') : (unsigned)(ch - '0' + 26);
}

const char *morse_code(char ch)
{
    if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'))
        return codes[index_of(ch)];
    return "";
}

uint8_t morse_make_question(char choices[MORSE_CHOICES][MORSE_MAX_LEN + 1],
                            uint8_t length, uint32_t (*random)(void))
{
    const unsigned correct = random() & 3u;
    const unsigned pivot = random() % length;
    unsigned offset = random() % MORSE_COUNT;
    for (unsigned i = 0; i < length; ++i) {
        const char ch = alphabet[random() % MORSE_COUNT];
        for (unsigned row = 0; row < MORSE_CHOICES; ++row)
            choices[row][i] = ch;
    }
    /* Draw distinct replacements at one position. The loop is bounded even
     * with a stuck random source: after the first collision it walks the pool. */
    for (unsigned row = 0; row < MORSE_CHOICES; ++row) {
        choices[row][length] = '\0';
        if (row != correct) {
            if (offset == index_of(choices[correct][pivot]))
                offset = (offset + 1u) % MORSE_COUNT;
            choices[row][pivot] = alphabet[offset];
            offset = (offset + 1u) % MORSE_COUNT;
        }
    }
    return (uint8_t)correct;
}

/* Local alarm audio setup/teardown follows F4HWN CW Trainer v7.0.0
 * (Johan Denoyer F4WAT and contributors, Apache-2.0; see README). */
static bool wait_cycles(const app_api_t *api, uint32_t duration)
{
    const uint32_t end = api->cycles_48mhz() + duration;
    for (;;) {
        if (api->get_key() == APP_KEY_EXIT)
            return false;
        if (app_cycles_reached(api->cycles_48mhz(), end))
            return true;
        api->delay_ms(1);
    }
}

bool morse_play(const app_api_t *api, const char *text, uint8_t wpm, uint16_t tone)
{
    const uint32_t dit = 57600000u / wpm;  /* 1200 ms/WPM at 48 MHz. */
    const uint16_t word = (uint16_t)((tone * 1353245u + 65536u) >> 17);
    api->audio_path(false);
    api->prepare_tone();
    api->bk_write(0x70u, 0x9c00u);
    api->bk_write(0x71u, 0);
    api->set_af(2);  /* ALAM: local tone, modulation stays muted. */
    api->delay_ms(20);
    api->audio_path(true);

    /* Match the resident beep's speaker settling time before the first mark. */
    bool finished = wait_cycles(api, 60u * 48000u);
    for (; *text && finished; ++text) {
        const char *code = morse_code(*text);
        for (; *code; ++code) {
            api->bk_write(0x71u, word);
            finished = wait_cycles(api, *code == '-' ? 3u * dit : dit);
            api->bk_write(0x71u, 0);
            if (finished) {
                if (code[1])
                    finished = wait_cycles(api, dit);
                else if (text[1])
                    finished = wait_cycles(api, 3u * dit);
            }
            if (!finished)
                break;
        }
    }
    api->audio_path(false);
    api->bk_write(0x70u, 0);
    api->set_af(APP_AF_MUTE);
    api->tones_off_rx();
    return finished;
}
