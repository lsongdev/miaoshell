#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* International Morse code with PARIS timing: dot 1 unit, dash 3, gap 1
   between symbols, 3 between letters, 7 between words. Pure C, no ESP APIs. */

#define MORSE_MAX_SYMBOLS 7

/* Code for a letter, digit or punctuation mark ("." and "-"), or NULL. */
const char *morse_encode(char c);
/* Character for a code, or 0 if it is not in the table. */
char morse_decode(const char *code);
uint32_t morse_unit_ms(int wpm);
/* Playback length of `text` in units, including the final letter gap. */
uint32_t morse_duration_units(const char *text);

/* Straight-key decoder: feed the key state continuously. */
typedef struct {
    uint32_t unit_ms, since;
    bool down, overflow, word_pending;
    char code[MORSE_MAX_SYMBOLS + 1];
    size_t length;
} morse_keyer_t;

void morse_keyer_init(morse_keyer_t *k, uint32_t unit_ms);
/* Returns a decoded character ('?' if unknown), ' ' after a word gap, or 0. */
char morse_keyer_update(morse_keyer_t *k, bool down, uint32_t now);
void morse_keyer_clear(morse_keyer_t *k);

/* Text player: `tone` says whether the buzzer should sound right now.
   `text` must stay unchanged while the player runs. */
typedef struct {
    const char *text;
    size_t pos, symbol;
    uint32_t unit_ms, until;
    bool running, tone;
} morse_player_t;

void morse_player_start(morse_player_t *p, const char *text, uint32_t unit_ms, uint32_t now);
bool morse_player_update(morse_player_t *p, uint32_t now);
void morse_player_stop(morse_player_t *p);

#ifdef __cplusplus
}
#endif
