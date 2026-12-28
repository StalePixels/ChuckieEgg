/* What goes to the hardware in the vertical blank. The interrupt calls it, so it is in
 * main memory. */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>

#include "game.h"

uint8_t sprites[SPRITES * 5];
uint8_t screen_shows = PAGE_SCREEN_A;
volatile uint8_t ready;

void send_frame(void)
{
    if (!ready)
        return;
    ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, screen_shows >> 1);
    IO_SPRITE_SLOT = 0;
    z80_otir(sprites, 0x57, SPRITES * 5);
    ready = 0;
}
