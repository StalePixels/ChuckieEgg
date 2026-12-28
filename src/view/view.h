/* The bank `view`: the screen, a level, and the pages around the game. */
#ifndef VIEW_H
#define VIEW_H

#include "game.h"

/* Windows: MMU3, and MMU2 for a short time. src_end gives MMU2 back to the original. */
#define WIN ((uint8_t *)0x6000)
#define SRC ((uint8_t *)0x4000)
#define win(page) ZXN_NEXTREGA(REG_MMU3, page)
#define src(page) ZXN_NEXTREGA(REG_MMU2, page)
#define src_end() ZXN_NEXTREGA(REG_MMU2, PAGE_ORIG + 2)

/* Colours: ramps of letters, for the last argument of tile_put() */
#define C_WHITE   0
#define C_YELLOW  8
#define C_GREEN   16
#define C_CYAN    24
#define C_MAGENTA 32
#define C_RED     40
#define C_BLUE    48
#define C_ORANGE  56

/* view.c. A row counts from the bottom of the screen, 0 to 23, as in the original. */
extern uint8_t screen;          /* the first page of the screen that is drawn on */
void view_start(void);
void screen_other(void);        /* draw on the one that does not show */
void screen_flip(void);         /* show the one that is drawn on */
void screen_black(void);        /* a black screen, at once */
void scene_load(uint8_t n);     /* to PAGE_SCENE and to the screen */
void scene_colours(uint8_t n, uint8_t part);
void tile_put(uint8_t code, uint8_t col, uint8_t row, uint8_t colour);
void letter(uint8_t code, uint8_t col, uint8_t row, uint8_t colour);    /* of the loader */
void cell_clear(uint8_t col, uint8_t row);
void print(const uint8_t *text, uint8_t n, uint8_t col, uint8_t row, uint8_t colour);
void rect(uint8_t col, uint8_t row, uint8_t w, uint8_t h, uint8_t index);   /* row: its top */
void sprites_hide(void);

/* A line of text that moves to the left in the columns 1 to 30. */
extern const uint8_t *strip_text;
extern uint8_t strip_length, strip_colour, strip_round;     /* round: 1 for ever */
void strip_start(const uint8_t *text, uint8_t length, uint8_t colour, uint8_t round);
void strip_move(uint8_t row, uint8_t pixels);

/* play.c */
extern uint8_t players, player;                 /* 1 to 4 */
extern uint8_t scores[4][6];
void cast_start(void);
uint8_t level_play(void);                       /* DIED or CLEARED. `aborted` can be set */

#endif
