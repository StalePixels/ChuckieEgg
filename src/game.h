/* What the program is made of: the memory plan, the clock, the sound and the view.
 * rules/rules.h has the rules. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "spooge.h"
#include "rules/rules.h"

/* --- Memory: 8K pages. SPO/OGE's own are in spooge.h ----------------------
 *
 * 18 to 23    one screen of Layer 2
 * 46, 47      the bank `view`
 * 48 to 50    the original, from 0x8214 (gfx/pictures.json)
 * 51          its loader, from 0x5CCB
 * 52, 53      the tiles, 64 bytes each
 * 54          the cast, 256 bytes a picture
 * 55          the loader's font
 * 56 to 61    the background of the screen that shows
 * 62 to 67    the other screen of Layer 2
 * 68 to 81    the sounds of speech (tools/speech.py)
 * 82 to 85    the packed backgrounds (tools/art/scenes.py)
 * 86          the copper's list
 *
 * During the game MMU0 to MMU2 hold the original, and MMU3 is a window. */
#define BANK_VIEW     23
#define PAGE_ORIG     48
#define PAGE_LOADER   51
#define PAGE_TILES    52
#define PAGE_CAST     54
#define PAGE_LETTERS  55
#define PAGE_SCENE    56
#define PAGE_SCREEN_A SPO_PAGE_L2
#define PAGE_SCREEN_B 62
#define PAGE_SPEECH   68
#define PAGE_SCENES   82
#define PAGE_COPPER   86

/* The data of the game's own in the NEX, in this order (Makefile). */
#define SPEECH_PAGES  14
#define SCENES_PAGES  4
#define SIZE_OWN      ((SPEECH_PAGES + SCENES_PAGES) * 8192UL)

/* An address of the original, as a pointer. */
#define ORIG(a) ((uint8_t *)((uint16_t)(a) - 0x8214))

/* --- The clock: main.c ----------------------------------------------------
 *
 * How long the original's code took is counted in 1/3500000 of a second, the clock of its
 * Spectrum. A video frame is 1/50 or 1/60 of a second. */
extern uint32_t frame_t;        /* a video frame in that unit */
uint8_t frame_next(void);       /* shows the sprites, and waits. Returns the frames since the last call */
void wait_t(uint32_t t);        /* a still picture for this time */

/* --- Sound: sound.c ------------------------------------------------------ */

void sound_start(void);         /* counts the lines of a frame: 50 or 60 Hz. Sets frame_t */
void sound_frame(void);         /* in the interrupt */
void sound_stop(void);
void beep(uint8_t pitch, uint8_t length);
void tune(uint16_t notes);      /* the address of a tune of the original */
uint8_t tune_plays(void);
void say(uint8_t sentence);     /* lost while one is spoken */
void say_one_of(uint16_t table);
extern volatile uint8_t speaks;
void wait_speech(void);

/* --- Keys: keys.c -------------------------------------------------------- */

uint8_t key_down(uint8_t port, uint8_t bits);   /* a half row of the keyboard */
void keys_scan(void);           /* in the interrupt */
void keys_forget(void);
uint8_t key_get(void);          /* a letter as the Spectrum's ROM gives it, or 0 */

/* --- To the hardware in the vertical blank: send.c ----------------------- */

#define SPRITES 9
extern uint8_t sprites[SPRITES * 5];
extern uint8_t screen_shows;    /* the page of the screen to show */
extern volatile uint8_t ready;  /* 1: send all this in the next blank */
void send_frame(void);

/* --- What the rules did ---------------------------------------------------*/

#define CELLS 4
extern uint16_t cells[CELLS];   /* cells of the map that are empty now */
extern uint8_t cells_n, lives_show;
extern uint8_t keys_type;       /* 0, 1 or 2: a line of the original's table */
extern uint8_t aborted;         /* CAPS SHIFT and A */

/* Bank view: everything else. */
void *game_run(void);

#endif
