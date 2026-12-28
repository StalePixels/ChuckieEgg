/* The rules of play. See rules.h and docs/map.md. */
#include "rules.h"

game_t g;
uint8_t maps[5][MAP_SIZE];
uint8_t keys;
uint32_t spent;

#define map (maps[0])

/* The random numbers of the hens: bits 0 and 1 of the first 256 bytes of the Spectrum's
 * ROM, four in a byte, the first in the lowest bits. The ROM of the Next has other bytes
 * in some of these places. */
static const uint8_t chances[64] = {
    0xDF, 0x7F, 0x86, 0xC3, 0xDB, 0xFF, 0x86, 0x05, 0x01, 0xFF, 0xFF, 0xFF,
    0x19, 0xAD, 0x25, 0x2C, 0x10, 0x07, 0xD5, 0x56, 0x5D, 0x16, 0x1D, 0xE7,
    0xFF, 0x5F, 0x02, 0x51, 0x55, 0xC6, 0x86, 0x19, 0x86, 0x20, 0xB3, 0xD2,
    0x1B, 0xAD, 0xE4, 0x05, 0x29, 0x27, 0x6F, 0x49, 0x60, 0x90, 0x06, 0x4F,
    0x06, 0x79, 0xFE, 0x64, 0xDB, 0x87, 0x18, 0x24, 0xE7, 0x9B, 0x53, 0x67,
    0x3B, 0x32, 0xE2, 0x98
};

/* What each part of the original's loop takes, in T-states (test/rules/time.py). */
#define T_PASS 156
#define T_PASS_AIR 405
#define T_PLAYER 22100
#define T_CLIMB 2200
#define T_CLIMB_LOOK 20300
#define T_AIR_UP 18900
#define T_DUCK 39000
#define T_LIFT 2600
#define T_HEN 9900
#define T_COUNT 1700
#define T_SCORE 3400
#define T_SHIFT 1660            /* to draw him or the duck one pixel more to the right in a cell */

#ifdef HOST                     /* how often each part ran, for test/rules/time.py */
long part[16];
#define TIME(n, t) (++part[n], spent += (t))
#define SHIFTS(n) (part[13] += (n))
#else
#define TIME(n, t) (spent += (t))
#define SHIFTS(n)
#endif

static uint16_t at(uint8_t x, uint8_t y)
{
    return ((uint16_t)(y & 0xF8) << 2) + (x >> 3);
}

#define SOLID(c) ((c) >= T_FLOOR)

static void beep(uint8_t pitch, uint8_t length)
{
    spent += (uint16_t)(26 * pitch + 47) * (uint32_t)length;
    on_beep(pitch, length);
}

/* The duck has the player. The original looks each time it draws one of the two. */
static uint8_t duck_has(void)
{
    uint8_t v = g.x + 8;

    if (v < 8)
        v = 0xFF;
    if (v < g.duck_x)
        return 0;
    v = v < 0x10 ? 0 : v - 0x10;
    if (v >= g.duck_x)
        return 0;
    v = g.y + 9;
    if (v < g.duck_y)
        return 0;
    v = v < 0x12 ? 0 : v - 0x12;
    return v < g.duck_y;
}

static void drawn(uint8_t x)
{
    x &= 7;
    SHIFTS(x);
    spent += x * (uint16_t)T_SHIFT;
}

static uint8_t player_drawn(void)
{
    drawn(g.x);
    return duck_has();
}

static uint8_t duck_drawn(void)
{
    drawn(g.duck_x);
    return duck_has();
}

/* A hen at x, y has the player. Fault: x near the right edge wraps to the left. */
static uint8_t hen_has(uint8_t x, uint8_t y)
{
    uint8_t v = x + 5;

    if (v < g.x)
        return 0;
    v = v < 0x0D ? 0 : v - 0x0D;
    if (v >= g.x || y >= g.y)
        return 0;
    return (uint8_t)(y + 0x1C) >= g.y;
}

void score_add(uint8_t n)
{
    uint8_t i;

    TIME(10, T_SCORE);
    for (; n; --n)
        for (i = 4; ++g.score[i] == 10; --i)
            g.score[i] = 0;
    if (g.score[1] == g.life_digit)
        return;
    g.life_digit = g.score[1];
    on_life(g.lives++);
}

/* Counts three digits down. 1: they were 0. The first digit is then 0xFF. */
static uint8_t digits_down(uint8_t *d)
{
    TIME(9, T_COUNT);
    if (--d[2] != 0xFF)
        return 0;
    d[2] = 9;
    if (--d[1] != 0xFF)
        return 0;
    d[1] = 9;
    return --d[0] == 0xFF;
}

static void bonus_down(void)
{
    if (digits_down(g.bonus))
        g.bonus_on = 0;
}

uint8_t rules_bonus(void)
{
    bonus_down();
    score_add(1);               /* Fault: once more after the bonus is 0 */
    beep(0x1E, 4);
    return g.bonus_on;
}

/* ---- in the air ---- */

static uint8_t over_lift(void)
{
    uint8_t left = g.lift_x - 9;

    return g.x >= left && (uint8_t)(g.x - 0x13) < left;
}

/* The player falls on a lift. Returns its number from 1, or 0. */
static uint8_t lift_takes(void)
{
    uint8_t i, v;

    if (g.lift_x == NOBODY || !over_lift())
        return 0;
    for (i = 0; i < 2; ++i) {
        v = g.lift_y[i] + 0x0A;
        if ((uint8_t)(g.y - v) < 6) {
            g.on_lift = 1;
            g.air = GROUND;
            return i + 1;
        }
    }
    return 0;
}

/* The walls and the floor, after a move in the air. */
static void touch(void)
{
    uint16_t c = at(g.x, g.y) - 2 * MAP_W + 1;  /* under the feet */
    uint8_t v;

    if (g.dy != 1 && g.dx) {
        if (g.dx == 1 ? (g.x & 7) >= 3 && map[c + 1] == T_FLOOR
                      : (g.x & 7) < 4 && map[c - 1] == T_FLOOR)
            g.dx ^= 0xFE;
    }
    v = map[c];
    if (v == T_LADDER_L)
        v = map[c - 1];         /* a ladder is as good as the floor beside it */
    else if (v == T_LADDER_R)
        v = map[c + 1];
    if (v != T_FLOOR || (uint8_t)(g.y + 1) & 7)
        return;
    g.air = GROUND;
    if (g.dir == CLIMB)
        g.dir = RIGHT;
}

/* One pixel up or down, when its time has come. */
static uint8_t rise_or_fall(void)
{
    uint8_t v;

    if (g.dy == 1 && g.y < 0xA7) {
        v = g.delay + 0x0A;     /* slower and slower */
        if (v == 4) {
            g.dy = 0;
            v = 0;
        }
    } else if (g.dy == 1 || g.dy == 0) {
        if (g.dy)
            ++g.y;
        g.dy = 0xFF;
        v = 0xFA;
    } else {
        v = g.delay - 0x0A;     /* faster and faster */
        if (v < 0x28)
            v = 0x28;
    }
    g.delay = g.count = v;
    v = g.y + g.dy;
    if (v < 0x10)
        return DIED;
    g.y = v;
    return GOES_ON;
}

/* One pass in the air. */
static uint8_t air_pass(void)
{
    uint8_t n, i;

    if (g.pass == 1) {
        g.x += g.dx;
        if (!g.x)
            g.dx = 1;
        else if (g.x >= 0xEE)
            g.dx = 0xFF;
        n = lift_takes();
        if (n) {
            i = g.lift_y[n - 1];
            n = player_drawn();
            g.y = i + 0x11;
            on_word(WORDS_LIFT);
            return n;
        }
        if (g.air == SLIP) {
            if (--g.delay == 0) {
                g.air = FLY;
                g.dx = 0;
                g.delay = 0xFA;
                g.dy = 0xFF;
                return player_drawn();
            }
            goto moved;
        }
    } else if (g.air == SLIP)
        return GOES_ON;
    if (--g.count)
        return GOES_ON;
    TIME(12, T_AIR_UP);
    if (rise_or_fall())
        return DIED;
moved:
    if (player_drawn())
        return DIED;
    touch();
    return GOES_ON;
}

/* ---- once a step ---- */

static void lift_up(uint8_t *y)
{
    if (++*y >= 0xA6)
        *y = 3;
}

static uint8_t lifts(void)
{
    if (g.lift_x != NOBODY) {
        TIME(7, T_LIFT);
        lift_up(&g.lift_y[0]);
        lift_up(&g.lift_y[1]);
    }
    /* Fault: only a jump ends on_lift, so a player who walks off it still goes up. */
    if (g.on_lift && ++g.y >= 0xA5)
        return DIED;
    return GOES_ON;
}

static uint8_t duck(void)
{
    uint8_t v;

    TIME(6, T_DUCK);
    if (g.duck_x < g.x) {
        if (g.duck_vx != 5)
            ++g.duck_vx;
    } else if (g.duck_x != g.x && g.duck_vx != 0xFB)
        --g.duck_vx;
    if (g.duck_y < g.y) {
        if (g.duck_vy != 5)
            ++g.duck_vy;
    } else if (g.duck_y != g.y && g.duck_vy != 0xFB)
        --g.duck_vy;
    if (duck_drawn())
        return DIED;

    v = g.duck_x + g.duck_vx;
    if (g.duck_vx & 0x80) {
        if (v > g.duck_x) {
            v = g.duck_x - g.duck_vx;
            g.duck_vx = 5;
        }
    } else if (v >= 0xEE) {
        v = g.duck_x - g.duck_vx;
        g.duck_vx = 0xFB;
    }
    g.duck_x = v;
    v = g.duck_y + g.duck_vy;
    if (v >= 0xA6) {
        v = g.duck_y - g.duck_vy;
        g.duck_vy = 0xFB;
    } else if (v < 0x14) {
        v = g.duck_y - g.duck_vy;
        g.duck_vy = 5;
    }
    g.duck_y = v;
    if (g.level < 8) {          /* in the cage */
        g.duck_x = 0x08;
        g.duck_y = 0x98;
    }
    v = duck_drawn();
    g.duck_flap ^= 1;
    return v;
}

/* An egg or some seed where the player is. */
static uint8_t pick_up(void)
{
    uint16_t c = at(g.x + 8, g.y - 8);
    uint8_t v = map[c];

    if (v != T_EGG && v != T_SEED)
        return GOES_ON;
    map[c] = T_EMPTY;
    on_cell(c);
    if (v == T_SEED) {
        score_add(5);
        g.bonus_in = g.time_in = 0xFF;
        g.trill = 0xFF;
        return GOES_ON;
    }
    v = g.level >> 2;
    score_add(v < 9 ? (uint8_t)(v + 1) * 10 : 100);
    g.trill = 0xFF;
    return --g.eggs ? GOES_ON : CLEARED;
}

static uint8_t hen(void)
{
    hen_t *h;
    uint8_t r, s, x, y, v, n;

    if (g.level >= 8 && g.level < 16)
        return GOES_ON;
    ++g.random;
    r = chances[g.random >> 2] >> ((g.random & 3) << 1);
    if (++g.hen_turn == HENS)
        g.hen_turn = 0;
    h = &g.hen[g.hen_turn];
    x = h->x;
    if (x == NOBODY)
        return GOES_ON;
    TIME(8, T_HEN);
    y = h->y;
    s = h->state;
    if (hen_has(x, y))
        return DIED;

    if (s >= 7) {               /* it has eaten */
        s -= 6;
        h->state = s;
        if (hen_has(s == 2 ? x : x - 8, y))
            return DIED;
        return hen_has(x, y);
    }
    if (s < 3) {
        if (!(x & 4)) {
            v = s == 2 ? x + 8 : x - 8;
            if (x < 0xF8 && (s == 2 || x >= 8)) {
                uint16_t c = at(v, y);

                if (map[c] == T_SEED) {
                    map[c] = T_EMPTY;
                    on_cell(c);
                    h->state = s + 6;
                    /* The original jumps to a wrong address when the hen has him here. */
                    return hen_has(s == 2 ? x : x - 8, y);
                }
                n = map[at(v, y - 1)];
                if (n != T_FLOOR && n != T_LADDER_L && n != T_LADDER_R)
                    s = 3 - s;
            } else
                s = 3 - s;
            h->state = s;
        }
        x += s == 2 ? 4 : 0xFC;
        h->x = x;
        if (hen_has(x, y))
            return DIED;
        if (!(x & 4) || r & 1)
            return GOES_ON;
        for (n = 2; n; --n, r ^= 2)
            if (map[at(x, r & 2 ? y - 8 : y + 0x10)] == T_LADDER_L) {
                h->state = r & 2 ? 3 : 4;
                return GOES_ON;
            }
        return GOES_ON;
    }
    if (!(y & 4)) {
        if (map[at(x, s == 4 ? y + 0x10 : y - 8)] != T_LADDER_L)
            s = 7 - s;
        h->state = s;
    }
    y += s == 4 ? 4 : 0xFC;
    h->y = y;
    if (hen_has(x, y))
        return DIED;
    if (y & 4 || r & 1)
        return GOES_ON;
    for (n = 2; n; --n, r ^= 2)
        if (map[at(r & 2 ? x - 8 : x + 0x10, y - 8)] == T_FLOOR) {
            h->state = r & 2 ? 1 : 2;
            return GOES_ON;
        }
    return GOES_ON;
}

/* From a ladder to a floor beside it, when the feet are level with the floor. */
static void leave_ladder(void)
{
    uint16_t c;
    uint8_t v, dir;

    if ((uint8_t)(g.y + 1) & 7)
        return;
    c = at(g.x, g.y);
    if (keys & K_LEFT) {
        --c;
        dir = LEFT;
    } else if (keys & K_RIGHT) {
        c += 2;
        dir = RIGHT;
    } else
        return;
    if (SOLID(map[c]) || SOLID(map[c - MAP_W]))
        return;
    v = map[c - 2 * MAP_W];
    if (v && v < 9)
        g.dir = dir;
}

static void slip(void)
{
    g.air = SLIP;
    g.dx = g.dir ? 0xFF : 1;
    g.delay = 4;
}

static uint8_t walk(void)
{
    uint16_t c = at(g.dir ? g.x : g.x - 1, g.y);

    TIME(2, T_PLAYER);
    if (keys & K_LEFT) {
        if (g.x == 1 || SOLID(map[c]) || SOLID(map[c - MAP_W]))
            goto stands;
        --g.x;
        g.dir = LEFT;
        if (!(g.x & 3))
            beep(0x28, 5);
    } else if (keys & K_RIGHT) {
        if (g.x >= 0xEE || SOLID(map[c + 2]) || SOLID(map[c + 2 - MAP_W]))
            goto stands;
        ++g.x;
        g.dir = RIGHT;
        if (!(g.x & 3))
            beep(0x28, 6);
    } else {
stands:
        g.frame = 3;
    }
    g.frame = (g.frame + 1) & 3;
    if (player_drawn())
        return DIED;
    if (g.on_lift && g.lift_x != NOBODY && !over_lift())
        slip();
    return GOES_ON;
}

static void edge(void)
{
    uint8_t v;

    if (!(g.x & 7))
        return;
    v = map[at(g.x, g.y) - 2 * MAP_W + 1];
    if (!SOLID(v) && v != T_LADDER_L && v != T_LADDER_R)
        slip();
}

static uint8_t climb(void)
{
    uint8_t y = g.y + 1;
    uint16_t c;

    if (g.x & 7)
        return GOES_ON;
    TIME(4, T_CLIMB_LOOK);
    c = at(g.x, y);
    if (keys & K_UP && map[c] == T_LADDER_L) {
        g.y = y;
        if (!(y & 3))
            beep(0x1E, 0x14);
    } else {
        c -= 2 * MAP_W;
        if (!(y & 7))
            c -= MAP_W;
        if (!(keys & K_DOWN) || map[c] != T_LADDER_L)
            return player_drawn();
        --g.y;
        if (!(g.y & 3))
            beep(0x1E, 0x15);
    }
    TIME(3, T_CLIMB);
    g.dir = CLIMB;
    g.frame = (g.frame + 1) & 3;
    g.air = GROUND;
    return player_drawn();
}

static uint8_t step(void)
{
    uint8_t r;

    on_step();
    if (g.bonus_on && !--g.bonus_in) {
        g.bonus_in = 50;
        bonus_down();
    }
    if (!--g.duck_in) {
        g.duck_in = 12;
        if (duck())
            return DIED;
    }
    if (!--g.lift_in) {
        g.lift_in = 2;
        if (lifts())
            return DIED;
    }
    r = pick_up();
    if (r)
        return r;
    if (!--g.time_in) {
        g.time_in = 10;
        if (digits_down(g.time))
            return DIED;
        beep(4, 2);
    }
    if (!--g.hen_in) {
        g.hen_in = g.level < 32 ? 3 : 2;
        if (hen())
            return DIED;
    }
    if (!g.air) {
        if (keys & K_JUMP) {
            g.air = FLY;
            g.delay = 0x8C;
            g.count = 0;
            g.dy = 1;
            g.on_lift = 0;
            g.dx = 0;
            if (keys & K_RIGHT) {
                g.dx = 1;
                g.dir = RIGHT;
            } else if (keys & K_LEFT) {
                g.dx = 0xFF;
                g.dir = LEFT;
            }
            return GOES_ON;
        }
        leave_ladder();
        if (g.dir != CLIMB && walk())
            return DIED;
        if (!g.on_lift)
            edge();
    }
    return climb();
}

uint8_t rules_run(uint32_t time)
{
    uint8_t i, r, count;

    while (spent < time) {
        TIME(0, T_PASS);
        if (g.trill && !(g.pass & 15)) {
            r = g.trill--;
            if (!(r & 3))
                beep((g.trill & 0x1F) + 6, 2);
        }
        if (g.air) {
            TIME(1, T_PASS_AIR - T_PASS);
            if (g.pass == 1)
                beep(~g.y, 1);
            count = g.count;
            if (air_pass())
                return DIED;
            if (count == 1)
                for (i = 0; i < HENS && g.hen[i].x != NOBODY; ++i)
                    if (hen_has(g.hen[i].x, g.hen[i].y))
                        return DIED;
        }
        if (--g.pass)
            continue;
        g.pass = 0x82;
        r = step();
        if (r)
            return r;
    }
    return GOES_ON;
}

void rules_start(const uint8_t *hens, uint8_t lift_x)
{
    uint8_t i, n;

    g.x = 0x64;
    g.y = 0x17;
    g.frame = g.dir = 0;
    g.pass = 1;
    g.air = GROUND;
    g.on_lift = 0;
    g.lift_in = 5;
    g.bonus[0] = g.level < 9 ? g.level + 1 : 9;
    g.bonus[1] = g.bonus[2] = 0;
    n = g.level >> 4;
    g.time[0] = 9 - (n < 5 ? n : 5);
    g.time[1] = g.time[2] = 0;
    g.bonus_in = g.time_in = g.bonus_on = 1;
    g.duck_x = 0x08;
    g.duck_y = 0x98;
    g.duck_vx = g.duck_vy = 0;
    g.duck_in = 1;
    g.duck_flap = 0;
    g.lift_x = lift_x;
    g.lift_y[0] = 3;
    g.lift_y[1] = 0x43;
    g.hen_turn = 0;
    g.hen_in = 1;
    g.random = 0;
    g.trill = 0;
    g.life_digit = g.score[1];
    for (i = 0; i < 4 * HENS; ++i)
        ((uint8_t *)g.hen)[i] = NOBODY;
    if (hens) {
        n = g.level < 24 ? hens[0] : 4 * HENS;
        for (i = 0; i < n; ++i)
            ((uint8_t *)g.hen)[i] = hens[i + 1];
    }
}
