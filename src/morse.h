#ifndef MORSE_QUIZ_MORSE_H
#define MORSE_QUIZ_MORSE_H

#include "app_api.h"

#define MORSE_COUNT 36u
#define MORSE_MAX_LEN 10u
#define MORSE_CHOICES 4u

const char *morse_code(char character);
uint8_t morse_make_question(char choices[MORSE_CHOICES][MORSE_MAX_LEN + 1],
                            uint8_t length, uint32_t (*random)(void));
/* False means EXIT aborted playback. The local tone is cleaned up on return. */
bool morse_play(const app_api_t *api, const char *text, uint8_t wpm, uint16_t tone);

#endif
