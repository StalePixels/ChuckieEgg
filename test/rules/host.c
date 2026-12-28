/* Plays the rules on this computer beside a log of the original, and stops at the first
 * step that is different.   host TAPE LOG KEYS LEVEL EGGS [TIMES]
 * TIMES: a file for time.py, a line for each step with the original's time and what the
 * step did. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rules.h"

static unsigned char tape[20575];
#define ORIG(a) (tape + 1674 + (a) - 0x8214)
static char line[8192], *keys_text;
static FILE *log_, *times;
static int steps, lines_, sounds, words, want_level;
static struct { int pitch, length; } beeps[4000];
static int n_beeps;
static unsigned long long last_time;
static long mark;
extern long part[16];

/* The keys of a step, from the "STEP KEYS" lines. */
static uint8_t held(int step)
{
    static uint8_t k;
    while (*keys_text && atoi(keys_text) <= step) {
        k = 0;
        for (keys_text = strchr(keys_text, ' '); *keys_text != '\n'; ++keys_text)
            switch (*keys_text) {
            case '2': k |= K_UP; break;
            case 'W': k |= K_DOWN; break;
            case '9': k |= K_LEFT; break;
            case '0': k |= K_RIGHT; break;
            case 'Z': k |= K_JUMP; break;
            }
        ++keys_text;
    }
    return k;
}

static void hexs(char *to, const uint8_t *p, int n) { while (n--) to += snprintf(to, 3, "%02x", *p++); }

static void next_line(char kind)
{
    for (;;) {
        if (!fgets(line, sizeof line, log_)) { printf("same: %d steps, %d sounds, %d sentences\n", steps, sounds, words); exit(0); }
        ++lines_;
        if (!strncmp(line, "DONE", 4)) { printf("same: %d steps, %d sounds, %d sentences\n", steps, sounds, words); exit(0); }
        if (!strchr(line, '\n')) { printf("the log is cut at step %d\n", steps); exit(1); }
        if (line[0] == kind) return;
        if (line[0] == 'B') {
            unsigned long long t; int p, l; sscanf(line, "B %llu %d %d", &t, &p, &l);
            ++sounds;
            if (!n_beeps || beeps[0].pitch != p || beeps[0].length != l) {
                printf("DIFFERENT sound at line %d: %d %d, here %d of %d %d\n", lines_, p, l, n_beeps, beeps[0].pitch, beeps[0].length); exit(1);
            }
            memmove(beeps, beeps + 1, sizeof beeps[0] * --n_beeps);
        }
    }
}

void on_step(void)
{
    char ours[8192], *p = ours; unsigned long long t; int n;
    if (want_level >= 0) want_level = -1;
    next_line('S');
    if (n_beeps) { printf("DIFFERENT at line %d: sound %d %d is not in the original\n", lines_, beeps[0].pitch, beeps[0].length); exit(1); }
    ++steps;
    sscanf(line, "S %d %llu", &n, &t);
    if (times && last_time) {
        fprintf(times, "%lld", t - last_time);
        for (int i = 0; i < 16; ++i) fprintf(times, " %ld", part[i]);
        fprintf(times, " %ld\n", (long)spent - mark);
    }
    last_time = t; mark = spent; memset(part, 0, sizeof part);
    p += snprintf(p, 64, "S %d %llu ", n, t);
    hexs(p, &g.x, 5); p += 10; *p++ = ' ';
    hexs(p, &g.air, 6); p += 12; *p++ = ' ';
    hexs(p, &g.lift_in, 1); p += 2;
    char *orig = strchr(strchr(strchr(strchr(line, ' ') + 1, ' ') + 1, ' ') + 1, ' ') ; /* after state 1 */
    orig = strchr(orig + 1, ' ') + 1;       /* 733C.. */
    /* the parts of 733F..7377 that are state of the rules */
    uint8_t o[64]; for (int i = 0; i < 58; ++i) sscanf(orig + 2 * i, "%2hhx", o + i);
    uint8_t *m = o + 1 - 0x3F;              /* m[0x3F] is 733F */
    uint8_t want[64], have[64]; int k = 0;
#define C(a, v) (want[k] = m[a], have[k++] = (v))
    int from = k;
    C(0x3F, g.bonus[0]); C(0x40, g.bonus[1]); C(0x41, g.bonus[2]);
    C(0x42, g.time[0]); C(0x43, g.time[1]); C(0x44, g.time[2]);
    C(0x45, g.bonus_in); C(0x46, g.time_in); C(0x47, g.bonus_on);
    C(0x48, g.duck_x); C(0x49, g.duck_y); C(0x4A, g.duck_vx); C(0x4B, g.duck_vy); C(0x4C, g.duck_in); C(0x4D, g.duck_flap);
    C(0x50, g.lift_x);
    if (g.lift_x != NOBODY) { C(0x51, g.lift_y[0]); C(0x54, g.lift_y[1]); } C(0x55, g.on_lift); C(0x56, g.hen_turn);
    for (int i = 0; i < 20; ++i) C(0x57 + i, ((uint8_t *)g.hen)[i]);
    C(0x6B, g.hen_in); C(0x6C, g.random); C(0x6E, g.life_digit); C(0x70, g.trill);
    (void)from;
    char rest[2048]; hexs(rest, g.score, 6); snprintf(rest + 12, 8, "%02x%02x%02x ", g.eggs, g.level, g.lives); hexs(rest + 19, maps[0], MAP_SIZE);
    char *tail = strchr(orig, ' ') + 1; tail[strcspn(tail, "\n")] = 0;
    char *b1 = strchr(line, ' '); b1 = strchr(b1 + 1, ' '); b1 = strchr(b1 + 1, ' ') + 1;
    char first[64]; hexs(first, &g.x, 5); first[10] = ' '; hexs(first + 11, &g.air, 6);
    memcpy(first + 8, b1 + 8, 2);           /* the log has it just before it is set */
    /* 7329 is not used */
    first[11 + 8] = b1[11 + 8]; first[11 + 9] = b1[11 + 9];
    if (strncmp(first, b1, 23) || memcmp(want, have, k) || strcmp(rest, tail)) {
        printf("DIFFERENT at step %d, line %d\n original %.23s\n here     %.23s\n", n, lines_, b1, first);
        for (int i = 0; i < k; ++i) if (want[i] != have[i]) printf("  item %d: original %02x, here %02x\n", i, want[i], have[i]);
        if (strcmp(rest, tail)) { int i = 0; while (rest[i] == tail[i]) ++i; printf("  score, eggs, level, lives or map, at %d: %.20s / %.20s\n", i, tail + i, rest + i); }
        exit(1);
    }
    keys = held(n);
}
void on_cell(uint16_t a) { (void)a; }
void on_beep(uint8_t p, uint8_t l) { beeps[n_beeps].pitch = p; beeps[n_beeps++].length = l; }
void on_word(uint8_t s) { (void)s; ++words; }
void on_life(uint8_t b) { (void)b; }

static void load_map(void) { memcpy(maps[0], ORIG(0xB3B0) + MAP_SIZE * (g.level & 7), MAP_SIZE); }

int main(int n, char **a)
{
    FILE *f = fopen(a[1], "rb"); fread(tape, 1, sizeof tape, f); fclose(f);
    log_ = fopen(a[2], "r");
    f = fopen(a[3], "r"); keys_text = calloc(1, 1 << 20); fread(keys_text, 1, (1 << 20) - 1, f);
    int level = atoi(a[4]), eggs = atoi(a[5]);
    if (n > 6) times = fopen(a[6], "w");
    g.level = level; g.eggs = eggs; g.lives = 200;
    for (int i = 0; i < 5; ++i) { load_map(); if (i) memcpy(maps[i], maps[0], MAP_SIZE); }
    for (;;) {
        rules_start(g.level >= 8 && g.level < 16 ? 0 : ORIG(0x9470) + 21 * (g.level & 7), ORIG(0x978B)[4 * (g.level & 7) + 2]);
        uint8_t r;
        last_time = 0;
        mark = spent = 0;
        do { mark -= spent; spent = 0; r = rules_run(60000); } while (r == GOES_ON);
        memcpy(maps[1], maps[0], MAP_SIZE);
        if (r == CLEARED) {
            while (g.bonus_on) rules_bonus();
            ++g.level; g.eggs = 12; load_map();
        } else {
            if (--g.lives == 0) { printf("same to the end of the game: %d steps, %d sounds, %d sentences\n", steps, sounds, words); exit(0); }
        }
    }
}
