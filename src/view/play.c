/* A level: its picture, the panel, and the cast as sprites. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <z80.h>

#include "view/view.h"

uint8_t players, player;
uint8_t scores[4][6];

/* --- the cast ---------------------------------------------------------------------------- */

#define PIC_HEN   16            /* a hen has the pictures 17 to 24 */
#define PIC_LIFT  25

/* A lift is our own: the original draws a bar. Indexes of the palette `cast`. */
static const uint8_t lift_rows[6][16] = {
    { 68, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 67, 66 },
    { 67, 69, 69, 70, 70, 69, 69, 70, 70, 69, 69, 70, 70, 69, 69, 65 },
    { 67, 69, 70, 70, 69, 69, 70, 70, 69, 69, 70, 70, 69, 69, 70, 65 },
    { 66, 65, 65, 65, 65, 65, 65, 65, 65, 65, 65, 65, 65, 65, 65, 64 },
    { 227, 227, 66, 65, 227, 227, 227, 227, 227, 227, 227, 227, 66, 65, 227, 227 },
    { 227, 227, 227, 65, 227, 227, 227, 227, 227, 227, 227, 227, 65, 227, 227, 227 },
};

void cast_start(void)
{
    uint16_t n;
    const uint8_t *p;

    win(PAGE_CAST);
    IO_SPRITE_SLOT = 0;
    for (n = 25 * 256, p = WIN; n; --n)
        IO_SPRITE_PATTERN = *p++;
    for (n = 0; n != 256; ++n)
        IO_SPRITE_PATTERN = n < 96 ? ((const uint8_t *)lift_rows)[n] : PIC_TRANSPARENT;
    sprites_hide();
}

/* y counts from the bottom to the top row of the picture. */
static void sprite(uint8_t n, uint8_t x, uint8_t y, uint8_t picture)
{
    uint8_t *s = sprites + n * 5;

    s[0] = x + 32;
    s[1] = 191 + 32 - y;
    s[2] = x >= 224;
    s[3] = 0xC0 | picture;
    s[4] = 0;
}

static void sprite_off(uint8_t n)
{
    sprites[n * 5 + 3] = 0x40;
}

/* A thing that the rules move some pixels at a time. It shows on its way there. */
typedef struct {
    uint8_t x, y;               /* where it is */
    int8_t dx, dy;              /* where it was, from there */
    uint8_t since;              /* steps since the move */
} way_t;

static way_t duck_way, hen_way[HENS];
static uint8_t steps_seen;

static void way_set(way_t *w, uint8_t x, uint8_t y)
{
    w->x = x;
    w->y = y;
    w->dx = w->dy = 0;
    w->since = 0;
}

static void way_look(way_t *w, uint8_t x, uint8_t y, uint8_t steps)
{
    if (x == w->x && y == w->y) {
        if (w->since < 240)
            w->since += steps;
        return;
    }
    w->dx = (int8_t)(w->x - x);
    w->dy = (int8_t)(w->y - y);
    w->x = x;
    w->y = y;
    w->since = 0;
}

static uint8_t way_part(int8_t d, uint8_t since, uint8_t length)
{
    if (since >= length)
        return 0;
    return (uint8_t)(int8_t)((int16_t)d * (uint8_t)(length - since) / length);
}

static void cast_show(uint8_t steps)
{
    uint8_t i, s, x, y, length;
    hen_t *h = g.hen;
    way_t *w = hen_way;

    way_look(&duck_way, g.duck_x, g.duck_y, steps);
    sprite(0, g.duck_x + way_part(duck_way.dx, duck_way.since, 12), g.duck_y + way_part(duck_way.dy, duck_way.since, 12),
           8 + (g.duck_flap ^ 1) + (g.x < g.duck_x ? 2 : 0));
    sprite(1, g.x, g.y, g.air ? g.dir + 1 : g.dir + g.frame);
    length = g.level < 32 ? 3 * HENS : 2 * HENS;
    for (i = 2; i != 2 + HENS; ++i, ++h, ++w) {
        if (h->x == NOBODY) {
            sprite_off(i);
            continue;
        }
        way_look(w, h->x, h->y, steps);
        s = h->state;
        x = h->x;
        y = h->y;
        if (s >= 7) {
            if (s == 7)
                x -= 8;
        } else {
            if (w->dy)
                s = y & 4 ? 4 : 3;
            else {
                if (w->dx)
                    s = w->dx < 0 ? 2 : 1;      /* its way, before a ladder */
                else if (s > 2)
                    s = 2;
                if (x & 4)
                    s += 4;
            }
            x += way_part(w->dx, w->since, length);
            y += way_part(w->dy, w->since, length);
        }
        sprite(i, x, y + 15, PIC_HEN + s);
    }
    for (i = 0; i != 2; ++i)
        if (g.lift_x == NOBODY)
            sprite_off(7 + i);
        else
            sprite(7 + i, g.lift_x, g.lift_y[i], PIC_LIFT);
}

/* --- the panel --------------------------------------------------------------------------- */

#define DIGIT 0x30              /* the codes of the large digits, and of the small ones */
#define SMALL 0x9E

static uint8_t shown[12];       /* score, bonus, time as they show */

static uint8_t score_col(uint8_t p)
{
    return 5 + 7 * p;
}

static void digit(uint8_t v, uint8_t col, uint8_t row, uint8_t font, uint8_t colour)
{
    cell_clear(col, row);
    tile_put(font + v, col, row, colour);
}

static void digits_show(uint8_t all)
{
    uint8_t i, col = score_col(player - 1);

    for (i = 0; i != 6; ++i)
        if (all || g.score[i] != shown[i])
            digit(shown[i] = g.score[i], col + i, 23, DIGIT, C_YELLOW);
    /* below 0 the first digit is 0xFF: the original then shows the last number */
    if (g.bonus[0] != 0xFF)
        for (i = 0; i != 3; ++i)
            if (all || g.bonus[i] != shown[6 + i])
                digit(shown[6 + i] = g.bonus[i], 19 + i, 21, SMALL, C_YELLOW);
    if (g.time[0] != 0xFF)
        for (i = 0; i != 3; ++i)
            if (all || g.time[i] != shown[9 + i])
                digit(shown[9 + i] = g.time[i], 29 + i, 21, SMALL, g.time[0] ? C_YELLOW : C_RED);
}

static void hats(uint8_t p, uint8_t n)
{
    uint8_t i;

    for (i = 0; i != n && i != 6; ++i)
        tile_put(0xB6, score_col(p) + i, 22, 0);
}

static uint8_t lives[4];        /* a copy, from front.c */

void lives_are(const uint8_t *from)
{
    memcpy(lives, from, 4);
}

static void panel_draw(void)
{
    uint8_t i, n, v;

    print(ORIG(0x9764), 3, 0, 23, C_WHITE);
    for (i = 0; i != 32; ++i) {
        v = *ORIG(0x9767 + i);
        if (!v || i >= 29 || i == 11 || i == 12 || (i >= 19 && i <= 21) || i == 4)
            continue;
        tile_put(v, i, 21, i == 22 ? C_YELLOW : C_WHITE);
    }
    n = (g.level + 1) % 100;
    tile_put(SMALL + player, 4, 21, C_YELLOW);
    tile_put(SMALL + n / 10, 11, 21, C_YELLOW);
    tile_put(SMALL + n % 10, 12, 21, C_YELLOW);
    for (n = 0; n != players; ++n) {
        if (n == player - 1)
            continue;
        for (i = 0; i != 6; ++i)
            tile_put(DIGIT + scores[n][i], score_col(n) + i, 23, C_BLUE);
        hats(n, lives[n]);
    }
    /* one life is in play. Fault: with more than 6 there is no change */
    n = g.lives;
    hats(player - 1, n < 7 ? n - 1 : 6);
    digits_show(1);
}

/* --- a level ----------------------------------------------------------------------------- */

static void level_draw(void)
{
    uint8_t col, row, v;
    const uint8_t *p = maps[0];

    screen_other();
    scene_load(g.level & 7);
    for (row = 0; row != MAP_H; ++row)
        for (col = 0; col != MAP_W; ++col) {
            v = *p++;
            if (v)
                tile_put(v, col, row, 0);
        }
    panel_draw();
    scene_colours(g.level & 7, (g.level >> 3) % 3);
    sprites_hide();
    screen_flip();
}

static void happened(void)
{
    uint8_t i;

    for (i = 0; i != cells_n; ++i)
        cell_clear((uint8_t)cells[i] & 31, (uint8_t)(cells[i] >> 5));
    cells_n = 0;
    if (lives_show != 0xFF) {
        if (lives_show && lives_show < 7)
            tile_put(0xB6, score_col(player - 1) + lives_show - 1, 22, 0);
        lives_show = 0xFF;
    }
    digits_show(0);
}

#define SHOW_T   7800000UL      /* the level without anybody */
#define BONUS_T  66700UL        /* for each ten of the bonus */
#define WAIT_T   1704000UL

extern uint8_t steps;

uint8_t level_play(void)
{
    uint8_t r, i, n;
    uint8_t h = g.level & 7;

    rules_start(g.level >= 8 && g.level < 16 ? 0 : ORIG(0x9470) + 21 * (uint16_t)h, *ORIG(0x978B + 4 * h + 2));
    level_draw();
    say_one_of(0xB15F);
    way_set(&duck_way, g.duck_x, g.duck_y);
    for (i = 0; i != HENS; ++i)
        way_set(&hen_way[i], g.hen[i].x, g.hen[i].y);
    wait_t(SHOW_T);
    cells_n = 0;
    lives_show = 0xFF;
    steps = 0;
    spent = 0;
    frame_next();
    n = 1;
    do {
        r = rules_run(n * frame_t);
        if (aborted)
            return DIED;
        if (spent >= n * frame_t)
            spent -= n * frame_t;
        else
            spent = 0;
        cast_show(steps);
        steps = 0;
        happened();
        n = frame_next();
        if (n > 4)
            n = 4;
    } while (r == GOES_ON);
    if (r == DIED)
        return r;
    spent = 0;
    while (g.bonus_on) {
        rules_bonus();
        happened();
        wait_t(BONUS_T);
    }
    spent = 0;
    wait_t(2 * WAIT_T);
    return r;
}
