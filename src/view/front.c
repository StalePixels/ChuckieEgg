/* The pages around the game: the loader's page, the title, the keys, the messages between
 * two levels, and the names for the table of scores. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "view/view.h"

/* Texts of the original (docs/map.md). */
#define TEXT_TITLE        0x9630
#define TEXT_SCORES       0x97AF
#define TEXT_SCORES_HEAD  0xABF2
#define TEXT_INSTRUCTIONS 0x8390
#define TEXT_REDEFINE     0xAC02
#define TEXT_KEYS         0xAC54
#define TEXT_SCROLL_1     0xAC7C
#define TEXT_SCROLL_2     0xACCA
#define TEXT_PLAYERS      0xAD21
#define TEXT_OVER         0xAD3F
#define TEXT_PLAYER       0xAD49
#define TEXT_LEVEL        0xAD52
#define TEXT_TIME         0xAD5A
#define TEXT_ENTER        0xAD67
#define TUNE_TITLE        0xAE0C
#define TUNE_DEATH        0xAE6A
#define WORDS_DEATH       0xABEA

#define SAY_NAME          7
#define SAY_TITLE         0x14
#define SAY_INSTRUCTIONS  0x18
#define SAY_PLAYER        0x19

#define SCENE_TITLE 8
#define SCENE_BOARD 9

/* Times of the original, in T-states. */
#define SCROLL_T 33000UL        /* a pixel of the text on the title */
#define SLIDE_T  20000UL        /* a pixel of a message */
#define RING_T   142000UL       /* a frame of the change of screens */
#define QUAD_T   290000UL
#define DELAY_T  1704000UL

#define BOX 22                  /* dark red, in the common palette */

static uint8_t eggs[4], levels[4], lives[4];
static uint8_t tune_done;

void lives_are(const uint8_t *from);

#define KEY_S    key_down(0xFD, 2)
#define KEY_R    key_down(0xFB, 8)
#define KEY_I    key_down(0xDF, 4)

/* Moves the strip for one picture. `t` is the time of a pixel. Returns the pixels. */
static uint8_t strip_step(uint8_t row, uint16_t t)
{
    static uint32_t left;
    uint8_t n = 0;

    left += frame_next() * frame_t;
    while (left >= t) {
        left -= t;
        if (n < 32)
            ++n;
    }
    if (n)
        strip_move(row, n);
    return n;
}

static void strip_run(uint8_t row, uint16_t pixels)
{
    uint8_t n;

    while (pixels) {
        n = strip_step(row, SLIDE_T);
        pixels = pixels > n ? pixels - n : 0;
    }
}

/* A message that goes past on a black screen. */
static void message(uint16_t text, uint8_t length, uint8_t colour)
{
    strip_start(ORIG(text), length, colour, 0);
    strip_run(12, 8 * (uint16_t)length + 256);
}

/* --- changes of screens ------------------------------------------------------------------ */

static const uint8_t ring_colours[6] = {
    64 + C_BLUE + 4, 64 + C_RED + 3, 64 + C_MAGENTA + 3, 64 + C_GREEN + 3, 64 + C_CYAN + 3, 64 + C_YELLOW + 3
};

static void ring(uint8_t col, uint8_t row, uint8_t w, uint8_t h, uint8_t index)
{
    rect(col, row, w, 1, index);
    rect(col, row - h + 1, w, 1, index);
    rect(col, row, 1, h, index);
    rect(col + w - 1, row, 1, h, index);
}

/* Frames from the middle: in colours, or black. */
static void iris(uint8_t black)
{
    uint8_t k;

    for (k = 0; k != 12; ++k) {
        ring(11 - k, 12 + k, 10 + 2 * k, 2 + 2 * k, black ? 0 : ring_colours[1 + (k & 3)]);
        wait_t(RING_T);
    }
}

/* Four sets of frames. */
static void quad(void)
{
    uint8_t k, d, c, black;

    sprites_hide();
    for (black = 0; black != 2; ++black)
        for (k = 0; k != 6; ++k) {
            d = 2 + 2 * k;
            c = black ? 0 : ring_colours[k];
            ring(5 - k, 6 + k, d, d, c);
            ring(25 - k, 18 + k, d, d, c);
            ring(5 - k, 18 + k, d + 8, d, c);
            ring(17 - k, 6 + k, d + 8, d, black ? 0 : k == 5 ? 64 + C_WHITE : ring_colours[k + 1]);
            wait_t(QUAD_T);
        }
}

/* --- the loader's page ------------------------------------------------------------------- */

static void loader_page(void)
{
    static uint8_t text[32];
    uint8_t row, col, c, colour;

    screen_other();
    scene_load(SCENE_BOARD);
    for (row = 0; row != 24; ++row) {
        src(PAGE_LOADER);
        memcpy(text, SRC + (0x601C - 0x5CCB) + ((uint16_t)row << 5), 32);
        src_end();
        for (col = 0; col != 32; ++col) {
            c = text[col];
            if (row < 2)
                colour = col >= 8 && col < 24 ? C_CYAN : C_WHITE;
            else if (row < 5)
                colour = row == 4 ? C_ORANGE : C_YELLOW;
            else if (row < 7)
                colour = C_WHITE;
            else
                colour = c == 0x60 ? C_RED : row < 13 ? C_CYAN : row < 19 ? C_GREEN : C_WHITE;
            if (c >= 0x60)
                letter(c - 0x60, col, 23 - row, colour);
            else if (c != ' ')
                tile_put(c, col, 23 - row, colour);
        }
    }
    scene_colours(SCENE_BOARD, 0);
    screen_flip();
    keys_forget();
    while (!key_get())
        frame_next();
}

/* --- the title --------------------------------------------------------------------------- */

static void scores_print(void)
{
    uint8_t n;

    print(ORIG(TEXT_SCORES_HEAD), 16, 16, 23, C_YELLOW);
    for (n = 0; n != 10; ++n)
        print(ORIG(TEXT_SCORES + 16 * n), 16, 16, 21 - 2 * n, n & 1 ? C_WHITE : C_CYAN);
}

static void title_page(void)
{
    static const uint8_t colours[22] = {        /* from the bottom row up */
        C_GREEN, C_GREEN, C_GREEN, C_GREEN, C_GREEN, C_GREEN, C_GREEN, C_GREEN, C_GREEN, C_GREEN, C_GREEN,
        C_ORANGE, C_ORANGE, C_YELLOW, C_ORANGE, C_YELLOW, C_YELLOW, C_YELLOW,
        C_MAGENTA, C_MAGENTA, C_MAGENTA, C_MAGENTA
    };
    uint8_t row;

    screen_other();
    scene_load(SCENE_TITLE);
    for (row = 0; row != 22; ++row)
        print(ORIG(TEXT_TITLE + 14 * row), 14, 0, row + 2, colours[row]);
    scores_print();
    scene_colours(SCENE_TITLE, 0);
    sprites_hide();
    screen_flip();
}

static void keys_line(uint8_t n, uint8_t colour)
{
    uint8_t col, row = 13 - 2 * n;

    rect(0, row, 32, 1, BOX);
    for (col = 0; col != 32; ++col) {
        uint8_t c = ORIG(TEXT_INSTRUCTIONS + 32 * ((row - 3) >> 1))[col];

        if (c && c != ' ')
            tile_put(c, col, row, colour);
    }
}

/* Shows the instructions until S. */
static void instructions(void)
{
    uint8_t row, n, k, clock = 0;

    screen_other();
    scene_load(SCENE_BOARD);
    rect(0, 1, 32, 2, 0);               /* for the text that moves */
    rect(0, 17, 32, 9, BOX);
    for (n = 0; n != 11; ++n) {
        row = 3 + 2 * n;
        print(ORIG(TEXT_INSTRUCTIONS + 32 * n), 32, 0, row, row > 17 || row < 9 ? C_CYAN : C_WHITE);
    }
    scene_colours(SCENE_BOARD, 0);
    screen_flip();
    wait_speech();
    say(SAY_INSTRUCTIONS);
    strip_start(ORIG(TEXT_SCROLL_2), 87, C_GREEN, 1);
    for (;;) {
        strip_step(0, SCROLL_T);
        if (!(++clock & 15))
            keys_line(keys_type, clock & 16 ? C_YELLOW : C_ORANGE);
        k = key_down(0xF7, 7);
        k = k & 1 ? 0 : k & 2 ? 1 : k & 4 ? 2 : keys_type;
        if (k != keys_type) {
            keys_line(keys_type, C_WHITE);
            keys_type = k;
            keys_line(k, C_YELLOW);
        }
        if (!speaks && KEY_S)
            return;
        if (KEY_R)
            return;
    }
}

/* The half row of the keyboard with a key down, and its bits. 0: none, or two rows. */
static uint8_t any_row, any_bits;

static uint8_t any_key(void)
{
    uint8_t i, port = 0xFE, b;

    any_bits = 0;
    for (i = 8; i; --i) {
        b = key_down(port, 31);
        if (b) {
            if (any_bits) {
                any_bits = 0;
                return 0;
            }
            any_bits = b;
            any_row = i;                /* 8 for 0xFE, 1 for 0x7F */
        }
        port = port << 1 | 1;
    }
    return any_bits;
}

/* Asks for five keys. Fault: the second key for a jump of type 3 stays the key 1. */
static void redefine(void)
{
    uint8_t *p = ORIG(0x8268);
    uint8_t n, i, b, port;

    keys_type = 2;
    memset(p, 0, 10);
    screen_other();
    scene_load(SCENE_BOARD);
    rect(0, 1, 32, 2, 0);
    print(ORIG(TEXT_REDEFINE), 32, 0, 17, C_GREEN);
    scene_colours(SCENE_BOARD, 0);
    screen_flip();
    while (any_key())
        frame_next();
    for (n = 0; n != 5; ++n) {
        print(ORIG(TEXT_REDEFINE + 32 + 10 * n), 10, 10, 14 - 2 * n, C_MAGENTA);
again:
        do
            frame_next();
        while (!any_key());
        port = 0xFF ^ (uint8_t)(1 << (8 - any_row));
        for (i = 0; i != n; ++i)
            if (p[2 * i] == (any_bits ^ 31) && p[2 * i + 1] == port)
                goto again;
        p[2 * n] = any_bits ^ 31;
        p[2 * n + 1] = port;
        for (b = 0; !(any_bits & 1); ++b)
            any_bits >>= 1;
        tile_put(*ORIG(TEXT_KEYS + 5 * (any_row - 1) + b), 22, 14 - 2 * n, C_YELLOW);
        while (any_key())
            frame_next();
    }
}

/* The title, until a game starts. */
static void title(void)
{
    title_page();
    if (!tune_done) {
        tune_done = 1;
        tune(TUNE_TITLE);
        do
            frame_next();
        while (tune_plays());
        say(SAY_TITLE);
    }
again:
    strip_start(ORIG(TEXT_SCROLL_1), 78, C_CYAN, 1);
    for (;;) {
        strip_step(0, SCROLL_T);
        if (KEY_S)
            return;
        if (KEY_I) {
            instructions();
            if (KEY_S)
                return;
        }
        if (KEY_R) {
            redefine();
            goto again;
        }
    }
}

/* --- a game ------------------------------------------------------------------------------ */

static void map_take(uint8_t to, uint8_t level)
{
    memcpy(maps[to], ORIG(0xB3B0 + MAP_SIZE * (uint16_t)(level & 7)), MAP_SIZE);
}

static void ask_players(void)
{
    uint8_t k, i;

    iris(0);
    iris(1);
    strip_start(ORIG(TEXT_PLAYERS), 29, C_MAGENTA, 0);
    strip_run(12, 232);
    while (!(k = key_down(0xF7, 15)))
        frame_next();
    for (players = 1; !(k & 1); ++players)
        k >>= 1;
    strip_run(12, 240);
    memset(scores, 0, sizeof scores);
    for (i = 0; i != 4; ++i) {
        eggs[i] = 12;
        levels[i] = 0;
        lives[i] = i < players ? 5 : 0;
        map_take(i + 1, 0);
    }
    *ORIG(TEXT_LEVEL + 6) = 0;
    player = 1;
}

/* The state of the player: from and to where it waits for his turn. */
static void player_in(void)
{
    uint8_t p = player - 1;

    memcpy(maps[0], maps[player], MAP_SIZE);
    memcpy(g.score, scores[p], 6);
    g.eggs = eggs[p];
    g.level = levels[p];
    g.lives = lives[p];
}

static void player_out(void)
{
    uint8_t p = player - 1;

    memcpy(maps[player], maps[0], MAP_SIZE);
    memcpy(scores[p], g.score, 6);
    eggs[p] = g.eggs;
    levels[p] = g.level;
    lives[p] = g.lives;
}

static void level_next(void)
{
    uint8_t n;

    quad();
    ++g.level;
    n = (g.level + 1) % 100;
    /* the original writes the number in its text, and so does this */
    *ORIG(TEXT_LEVEL + 7) = 0x9E + n % 10;
    *ORIG(TEXT_LEVEL + 6) = n > 9 ? 0x9E + n / 10 : 0;
    message(TEXT_LEVEL, 8, C_GREEN);
    map_take(0, g.level);
    g.eggs = 12;
}

/* Returns 0 when nobody has a life. */
static uint8_t life_lost(void)
{
    uint8_t i, late = g.time[0] == 0xFF;

    sound_stop();
    tune(TUNE_DEATH);
    do
        frame_next();
    while (tune_plays());
    say_one_of(WORDS_DEATH);
    wait_speech();
    wait_t(DELAY_T);
    screen_black();
    if (late)
        message(TEXT_TIME, 13, C_GREEN);
    --g.lives;
    player_out();
    if (!g.lives) {
        *ORIG(TEXT_PLAYER + 7) = '0' + player;
        message(TEXT_OVER, players == 1 ? 9 : 18, C_GREEN);
    }
    for (i = 4; i; --i) {
        if (player == players)
            player = 0;
        ++player;
        if (lives[player - 1])
            return 1;
    }
    return 0;
}

static void game(void)
{
    ask_players();
    for (;;) {
        player_in();
        if (players > 1) {
            wait_speech();
            say(SAY_PLAYER + player);
            *ORIG(TEXT_PLAYER + 7) = '0' + player;
            message(TEXT_PLAYER, 8, C_GREEN);
            wait_t(DELAY_T);
        }
        for (;;) {
            lives_are(lives);
            if (level_play() == DIED)
                break;
            memcpy(scores[player - 1], g.score, 6);
            level_next();
        }
        if (aborted || !life_lost())
            return;
    }
}

/* --- the names --------------------------------------------------------------------------- */

/* The line of the table that player p beats, from 0, or 10. */
static uint8_t line_of(uint8_t p)
{
    uint8_t n, i, a, b;

    for (n = 0; n != 10; ++n)
        for (i = 0; i != 6; ++i) {
            a = scores[p][i] + '0';
            b = *ORIG(TEXT_SCORES + 10 + 16 * n + i);
            if (a > b)
                return n;
            if (a < b)
                break;
        }
    return 10;
}

static void name_ask(uint8_t p, uint8_t line)
{
    uint8_t *to = ORIG(TEXT_SCORES + 16 * line);
    uint8_t i, c, at = 0, row = 21 - 2 * line, *q;

    for (q = ORIG(TEXT_SCORES + 159), i = 16 * (9 - line); i; --i, --q)
        *q = *(q - 16);
    memset(to, 0, 10);
    for (i = 0; i != 6; ++i)
        to[10 + i] = scores[p][i] + '0';

    screen_other();
    scene_load(SCENE_TITLE);
    rect(0, 23, 15, 22, 0);
    *ORIG(TEXT_ENTER + 11) = '1' + p;
    for (i = 0; i != 11; ++i)
        print(ORIG(TEXT_ENTER + 15 * i), 15, 0, 23 - 2 * i, i < 2 ? C_MAGENTA : i < 6 ? C_GREEN : C_CYAN);
    scores_print();
    scene_colours(SCENE_TITLE, 0);
    screen_flip();
    wait_speech();
    say(SAY_NAME);
    wait_speech();
    keys_forget();
    for (;;) {
        cell_clear(16 + at, row);
        tile_put(0xB7, 16 + at, row, 0);
        do
            frame_next();
        while (!(c = key_get()));
        if (c == 13)
            break;
        if (c == 12) {
            if (!at)
                continue;
            cell_clear(16 + at, row);
            to[--at] = 0;
        } else if (c >= ' ' && at != 9) {
            cell_clear(16 + at, row);
            if (c != ' ')
                tile_put(c, 16 + at, row, C_YELLOW);
            to[at++] = c;
        }
    }
}

static void names(void)
{
    uint8_t p, line, asked;

    iris(0);
    iris(1);
    for (p = 0; p != players; ++p) {
        line = line_of(p);
        asked = line != 10;
        if (asked) {
            name_ask(p, line);
            quad();
        }
    }
}

void *game_run(void)
{
    view_start();
    loader_page();
    for (;;) {
        aborted = 0;
        title();
        game();
        sound_stop();
        if (!aborted)
            names();
        else {
            keys_type = 0;
            tune_done = 0;
        }
    }
}
