/* The rules of the game: the state, and what one step of the original's main loop
 * changes in it. Nothing here draws or knows the hardware. docs/map.md has the rules.
 * A comment that starts with "Fault" marks a mistake of the original that is kept.
 *
 * A place is in pixels, y from the bottom of the screen up. The y of the player and of
 * the duck is their top row, that of a hen is its bottom row. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

#define MAP_W 32
#define MAP_H 21
#define MAP_SIZE (MAP_W * MAP_H)

/* Codes of the map. All others are scenery. */
#define T_EMPTY 0
#define T_LADDER_L 1
#define T_LADDER_R 2
#define T_EGG 3
#define T_SEED 4
#define T_FLOOR 5

/* player.dir: also the first picture of the row */
#define RIGHT 0
#define LEFT 4
#define CLIMB 0x0D

/* player.air */
#define GROUND 0
#define SLIP 1                  /* went over an edge: some steps sideways, then down */
#define FLY 2                   /* a jump or a fall */

#define HENS 5
#define NOBODY 0xFF

typedef struct {
    uint8_t x, y;
    uint8_t state;              /* 1 left, 2 right, 3 down, 4 up, 7 and 8 eats */
    uint8_t spare;
} hen_t;

typedef struct {
    uint8_t x, y, frame, dir;
    uint8_t pass;               /* passes to the next step */
    uint8_t air;
    uint8_t dx;                 /* in the air: 1, 0 or 0xFF */
    uint8_t delay;              /* passes for one pixel up or down */
    uint8_t count;              /* passes to the next one */
    uint8_t spare;
    uint8_t dy;                 /* 1, 0 or 0xFF */
    uint8_t lift_in;
    uint8_t bonus[3], time[3];  /* digits */
    uint8_t bonus_in, time_in, bonus_on;
    uint8_t duck_x, duck_y, duck_vx, duck_vy, duck_in, duck_flap;
    uint8_t lift_x, lift_y[2], on_lift;
    uint8_t hen_turn;
    hen_t hen[HENS];
    uint8_t hen_in, random;
    uint8_t life_digit;         /* the digit of the score that gave the last life */
    uint8_t trill;              /* the sound after an egg: what is left of it */
    uint8_t score[6];
    uint8_t eggs, level;
    uint8_t lives;
} game_t;

extern game_t g;

/* The map of the level, then the saved one of each player. The rules can look above the
 * top row of the first, as the original does. */
extern uint8_t maps[5][MAP_SIZE];

/* Keys, as the program reads them for one step. */
extern uint8_t keys;
#define K_UP 1
#define K_DOWN 2
#define K_LEFT 4
#define K_RIGHT 8
#define K_JUMP 16

/* Time that the original needed since the last call of rules_run, in T-states. */
extern uint32_t spent;

/* What happened. rules_run returns one of these. */
#define GOES_ON 0
#define DIED 1
#define CLEARED 2

/* Starts the level g.level. hens: 5 records of 4 bytes, or 0 for a level without hens. lift: the
 * x and the first y of the lifts. */
void rules_start(const uint8_t *hens, uint8_t lift_x);

/* Goes on until the original would have needed `time` T-states or more. */
uint8_t rules_run(uint32_t time);

/* Counts the bonus down by one and adds it to the score. 0: that was the last. */
uint8_t rules_bonus(void);

/* Adds n tens. */
void score_add(uint8_t n);

/* What the program does for the rules. */
void on_cell(uint16_t at);                      /* maps[0][at] is empty now */
void on_beep(uint8_t pitch, uint8_t length);
void on_word(uint8_t set);                      /* one of a set of eight sentences */
void on_life(uint8_t before);
#define WORDS_LIFT 0
void on_step(void);                             /* a step starts: set `keys` */

#endif
