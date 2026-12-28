/* The two screens of Layer 2, cells, texts and backgrounds. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <compress/zx7.h>

#include "view/view.h"
#include "dma/dma.h"
#include "sprite/sprite.h"

uint8_t screen = PAGE_SCREEN_A;

/* 8 x 8 pixels to a cell of a screen. `colour` goes to letters: indexes 64 to 127. */
static void tile_out(const uint8_t *from, uint8_t *to, uint8_t colour) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)from; (void)to; (void)colour;
__asm
    pop af
    pop hl
    pop de
    dec sp
    pop bc                    ; b: the colour
    push af
    ld c,8
tile_row:
    push bc
    ld a,b
    ld b,8
    ld c,a
tile_pixel:
    ld a,(hl)
    inc hl
    cp 0xE3
    jr z,tile_next
    bit 7,a
    jr nz,tile_store
    bit 6,a
    jr z,tile_store
    add a,c
tile_store:
    ld (de),a
tile_next:
    inc de
    djnz tile_pixel
    ld a,e
    sub 8
    ld e,a
    jr nc,tile_down
    dec d
tile_down:
    inc d
    pop bc
    dec c
    jr nz,tile_row
    ret
__endasm;
}
/* The same in C:
static void tile_out(const uint8_t *from, uint8_t *to, uint8_t colour)
{
    uint8_t x, y, p;

    for (y = 8; y; --y, to += 248)
        for (x = 8; x; --x, ++to) {
            p = *from++;
            if (p == PIC_TRANSPARENT)
                continue;
            *to = (p & 0xC0) == 64 ? p + colour : p;
        }
}
 */

/* A cell in WIN. */
static uint8_t *cell_open(uint8_t page, uint8_t col, uint8_t row)
{
    row = 23 - row;
    win(page + (row >> 2));
    return WIN + ((uint16_t)(row & 3) << 11 | (uint8_t)(col << 3));
}

static void draw(uint8_t page, uint16_t at, uint8_t col, uint8_t row, uint8_t colour)
{
    uint8_t *to = cell_open(screen, col, row);

    src(page);
    tile_out(SRC + at, to, colour);
    src_end();
}

void tile_put(uint8_t code, uint8_t col, uint8_t row, uint8_t colour)
{
    draw(PAGE_TILES + (code >> 7), (uint16_t)(code & 127) << 6, col, row, colour);
}

void letter(uint8_t code, uint8_t col, uint8_t row, uint8_t colour)
{
    draw(PAGE_LETTERS, (uint16_t)code << 6, col, row, colour);
}

void cell_clear(uint8_t col, uint8_t row)
{
    uint8_t *to = cell_open(screen, col, row), y;

    src(PAGE_SCENE + ((uint8_t)(23 - row) >> 2));
    for (y = 8; y; --y, to += 256)
        memcpy(to, to - 0x2000, 8);
    src_end();
}

void print(const uint8_t *text, uint8_t n, uint8_t col, uint8_t row, uint8_t colour)
{
    uint8_t c;

    for (; n; --n, ++col) {
        c = *text++;                    /* before tile_put() takes MMU2 */
        if (c && c != ' ')
            tile_put(c, col, row, colour);
    }
}

void rect(uint8_t col, uint8_t row, uint8_t w, uint8_t h, uint8_t index)
{
    uint8_t *to, y;
    uint16_t n = (uint16_t)w << 3;

    for (; h; --h, --row) {
        to = cell_open(screen, col, row);
        for (y = 8; y; --y, to += 256)
            sp_dma_fill(to, n, index);
    }
}

/* --- screens ----------------------------------------------------------------------------- */

void screen_other(void)
{
    screen = PAGE_SCREEN_A + PAGE_SCREEN_B - screen_shows;
}

void screen_flip(void)
{
    screen_shows = screen;
    frame_next();
}

static void screen_clear(void)
{
    uint8_t i;

    for (i = 0; i != 6; ++i) {
        win(screen + i);
        sp_dma_fill(WIN, 8192, 0);
    }
}

void screen_black(void)
{
    sprites_hide();
    screen_other();
    screen_clear();
    screen_flip();
}

/* --- backgrounds ------------------------------------------------------------------------- */

/* Item n of the packed backgrounds, in SRC (tools/art/scenes.py). */
static const uint8_t *packed(uint8_t n)
{
    const uint8_t *p = SRC + 3 * (uint16_t)n;
    uint8_t page;
    uint16_t at;

    src(PAGE_SCENES);
    page = p[0];
    at = p[1] | (uint16_t)p[2] << 8;
    src(PAGE_SCENES + page);
    return SRC + at;
}

#define SCENES 10

void scene_load(uint8_t n)
{
    uint8_t i;

    for (i = 0; i != 6; ++i) {
        const uint8_t *p = packed(6 * n + i);

        win(PAGE_SCENE + i);
        dzx7_standard((void *)p, WIN);
        src(PAGE_SCENE + i);
        win(screen + i);
        sp_dma_copy(SRC, WIN, 8192);
    }
    src_end();
}

void scene_colours(uint8_t n, uint8_t part)
{
    const uint8_t *p = packed(6 * SCENES + 3 * n + part);
    uint8_t i;

    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x10);     /* writes Layer 2's first */
    ZXN_NEXTREG(REG_PALETTE_INDEX, 128);
    for (i = 192; i; --i)
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
    src_end();
}

/* --- a text that moves ------------------------------------------------------------------- */

const uint8_t *strip_text;
uint8_t strip_length, strip_colour, strip_round;
static uint8_t strip_at, strip_x;

void strip_start(const uint8_t *text, uint8_t length, uint8_t colour, uint8_t round)
{
    strip_text = text;
    strip_length = length;
    strip_colour = colour;
    strip_round = round;
    strip_at = strip_x = 0;
}

void strip_move(uint8_t row, uint8_t pixels)
{
    uint8_t *to = cell_open(screen, 1, row), *p, y, n, c, v;
    const uint8_t *from;

    for (y = 8, p = to; y; --y, p += 256)
        memcpy(p, p + pixels, 240 - pixels);
    for (n = 240 - pixels; n != 240; ++n) {
        c = strip_at < strip_length ? strip_text[strip_at] : 0;
        src(PAGE_TILES + (c >> 7));
        from = SRC + ((uint16_t)(c & 127) << 6) + strip_x;
        for (y = 8, p = to + n; y; --y, p += 256, from += 8) {
            v = *from;
            *p = c && v != PIC_TRANSPARENT ? v == 63 ? 0 : v + strip_colour : 0;
        }
        src_end();
        if (++strip_x == 8) {
            strip_x = 0;
            if (strip_at < strip_length && ++strip_at == strip_length && strip_round)
                strip_at = 0;
        }
    }
}

/* --- the start --------------------------------------------------------------------------- */

void sprites_hide(void)
{
    uint8_t i;

    for (i = 0; i != SPRITES * 5; i += 5) {
        sprites[i + 3] = 0x40;
        sprites[i + 4] = 0;
    }
}

void view_start(void)
{
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU | 0x40);   /* sprite 0 in front */
    sp_spr_transparency_set(PIC_TRANSPARENT);
    sp_spr_clip_set(0, 255, 0, 191);
    cast_start();
    screen_black();
    /* the start-up leaves Layer 2 off when there is no loading picture */
    IO_LAYER_2_CONFIG = IL2C_SHOW_LAYER_2;
}
