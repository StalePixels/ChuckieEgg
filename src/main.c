/* The start, the clock, and what the rules call. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "mem/mem.h"
#include "irq/irq.h"
#include "file/file.h"
#include "game.h"

uint32_t frame_t;
uint16_t cells[CELLS];
uint8_t cells_n, lives_show = 0xFF, keys_type, aborted, steps;

static volatile uint8_t frames;
static uint8_t frames_seen;
static uint8_t vectors[32 + 31];

static void frame_interrupt(void)
{
    ++frames;
    send_frame();
    keys_scan();
    sound_frame();
}

uint8_t frame_next(void)
{
    uint8_t n;

    ready = 1;
    while (ready || frames == frames_seen)
        intrinsic_halt();
    n = frames - frames_seen;
    frames_seen += n;
    return n;
}

void wait_t(uint32_t t)
{
    uint32_t done;

    for (;;) {
        done = frame_next() * frame_t;
        if (done >= t)
            return;
        t -= done;
    }
}

void wait_speech(void)
{
    while (speaks)
        frame_next();
}

/* --- what the rules call ----------------------------------------------------------------- */

void on_cell(uint16_t at)
{
    if (cells_n != CELLS)
        cells[cells_n++] = at;
}

void on_beep(uint8_t pitch, uint8_t length)
{
    beep(pitch, length);
}

void on_word(uint8_t set)
{
    (void)set;                          /* the only set of the rules is that of the lifts */
    say_one_of(0xA399);
}

void on_life(uint8_t before)
{
    lives_show = before;
}

void on_step(void)
{
    static const uint8_t meaning[6] = { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_JUMP, K_JUMP };
    const uint8_t *p = ORIG(0x8250 + 12 * keys_type);
    uint8_t i, k = 0;

    ++steps;
    for (i = 0; i != 6; ++i, p += 2)
        if (key_down(p[1], ~p[0] & 31))
            k |= meaning[i];
    keys = k;
    if (key_down(0xFE, 1)) {            /* CAPS SHIFT */
        if (key_down(0xBF, 16)) {       /* H: wait for S */
            sound_stop();
            while (!key_down(0xFD, 2))
                frame_next();
        } else if (key_down(0xFD, 1))
            aborted = 1;
    }
}

/* --- the start --------------------------------------------------------------------------- */

static void load(void)
{
    uint8_t i, old = sp_mmu_slot_get(3);

    load_group(GROUP_TILES);
    load_group(GROUP_CAST);
    load_group(GROUP_LOADER);
    load_palette(SET_COMMON, RPC_SELECT_LAYER_2_PALETTE_0);
    load_palette(SET_CAST, RPC_SELECT_SPRITES_PALETTE_0);
    sp_nex_data_seek(0UL - SIZE_OWN);
    for (i = 0; i != SPEECH_PAGES + SCENES_PAGES; ++i) {
        sp_mmu_slot_map(3, PAGE_SPEECH + i);
        sp_nex_data_read((void *)0x6000, 8192);
    }
    sp_mmu_slot_map(3, old);
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    load();

    /* From here on the original is in MMU0 to MMU2, and no file is read. */
    ZXN_NEXTREGA(REG_MMU0, PAGE_ORIG);
    ZXN_NEXTREGA(REG_MMU1, PAGE_ORIG + 1);
    ZXN_NEXTREGA(REG_MMU2, PAGE_ORIG + 2);
    sound_start();
    sp_irq_im2_on((void *)(((uint16_t)vectors + 31) & ~31), frame_interrupt);
    sp_far16(game_run, SP_BANK16(BANK_VIEW));
    for (;;)
        ;
}
