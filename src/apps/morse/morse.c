#include "morse.h"
#include <ctype.h>
#include <string.h>

static const struct {
    char c;
    const char *code;
} table[] = {
    {'A', ".-"}, {'B', "-..."}, {'C', "-.-."}, {'D', "-.."}, {'E', "."}, {'F', "..-."},
    {'G', "--."}, {'H', "...."}, {'I', ".."}, {'J', ".---"}, {'K', "-.-"}, {'L', ".-.."},
    {'M', "--"}, {'N', "-."}, {'O', "---"}, {'P', ".--."}, {'Q', "--.-"}, {'R', ".-."},
    {'S', "..."}, {'T', "-"}, {'U', "..-"}, {'V', "...-"}, {'W', ".--"}, {'X', "-..-"},
    {'Y', "-.--"}, {'Z', "--.."},
    {'0', "-----"}, {'1', ".----"}, {'2', "..---"}, {'3', "...--"}, {'4', "....-"},
    {'5', "....."}, {'6', "-...."}, {'7', "--..."}, {'8', "---.."}, {'9', "----."},
    {'.', ".-.-.-"}, {',', "--..--"}, {'?', "..--.."}, {'\'', ".----."}, {'!', "-.-.--"},
    {'/', "-..-."}, {'(', "-.--."}, {')', "-.--.-"}, {'&', ".-..."}, {':', "---..."},
    {';', "-.-.-."}, {'=', "-...-"}, {'+', ".-.-."}, {'-', "-....-"}, {'_', "..--.-"},
    {'"', ".-..-."}, {'$', "...-..-"}, {'@', ".--.-."},
};
#define TABLE_SIZE (sizeof(table) / sizeof(table[0]))

const char *morse_encode(char c)
{
    char upper = (char)toupper((unsigned char)c);
    for (size_t i = 0; i < TABLE_SIZE; i++)
        if (table[i].c == upper) return table[i].code;
    return NULL;
}

char morse_decode(const char *code)
{
    for (size_t i = 0; i < TABLE_SIZE; i++)
        if (!strcmp(table[i].code, code)) return table[i].c;
    return 0;
}

uint32_t morse_unit_ms(int wpm) { return wpm > 0 ? 1200u / (uint32_t)wpm : 1200u; }

uint32_t morse_duration_units(const char *text)
{
    uint32_t units = 0;
    for (; *text; text++) {
        if (*text == ' ') { units += 4; continue; }   /* 3 after the letter + 4 = 7 */
        const char *code = morse_encode(*text);
        if (!code) continue;
        for (const char *s = code; *s; s++) units += (*s == '-' ? 3 : 1) + (s[1] ? 1 : 3);
    }
    return units;
}

/* ---- Keyer ----------------------------------------------------------------- */

void morse_keyer_init(morse_keyer_t *k, uint32_t unit_ms)
{
    memset(k, 0, sizeof(*k));
    k->unit_ms = unit_ms;
}

void morse_keyer_clear(morse_keyer_t *k)
{
    k->length = 0;
    k->code[0] = 0;
    k->overflow = false;
}

char morse_keyer_update(morse_keyer_t *k, bool down, uint32_t now)
{
    if (down != k->down) {
        if (!down) {
            /* Anything held for two units or longer counts as a dash. */
            bool dash = now - k->since >= 2 * k->unit_ms;
            if (k->length < MORSE_MAX_SYMBOLS) {
                k->code[k->length++] = dash ? '-' : '.';
                k->code[k->length] = 0;
            } else {
                k->overflow = true;
            }
        }
        k->down = down;
        k->since = now;
        return 0;
    }
    if (down) return 0;

    uint32_t idle = now - k->since;
    if (k->length && idle >= 3 * k->unit_ms) {
        char c = k->overflow ? 0 : morse_decode(k->code);
        morse_keyer_clear(k);
        k->word_pending = true;
        return c ? c : '?';
    }
    if (!k->length && k->word_pending && idle >= 7 * k->unit_ms) {
        k->word_pending = false;
        return ' ';
    }
    return 0;
}

/* ---- Player ---------------------------------------------------------------- */

void morse_player_start(morse_player_t *p, const char *text, uint32_t unit_ms, uint32_t now)
{
    *p = (morse_player_t){.text = text, .unit_ms = unit_ms, .until = now, .running = true};
}

void morse_player_stop(morse_player_t *p)
{
    p->running = false;
    p->tone = false;
}

static void step(morse_player_t *p)
{
    if (p->tone) {
        p->tone = false;
        const char *code = morse_encode(p->text[p->pos]);
        if (code[++p->symbol]) {
            p->until += p->unit_ms;
        } else {
            p->pos++;
            p->symbol = 0;
            p->until += 3 * p->unit_ms;
        }
        return;
    }
    for (;;) {
        char c = p->text[p->pos];
        if (!c) { p->running = false; return; }
        if (c == ' ') {
            p->pos++;
            p->until += 4 * p->unit_ms;
            return;
        }
        const char *code = morse_encode(c);
        if (!code) { p->pos++; continue; }   /* Unsupported characters are skipped. */
        p->tone = true;
        p->until += (code[p->symbol] == '-' ? 3 : 1) * p->unit_ms;
        return;
    }
}

bool morse_player_update(morse_player_t *p, uint32_t now)
{
    while (p->running && (int32_t)(now - p->until) >= 0) step(p);
    return p->running;
}
