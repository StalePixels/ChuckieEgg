/* The beeper of the original, its tunes and its speech, on the DAC.
 *
 * The original stops for each sound. Here a sound goes in a queue, and the rules add its
 * length to their time. The interrupt works out when the speaker changes, makes a level
 * of that for each video line, and adds the speech. The copper writes one level to the
 * DAC on each line, so the CPU stays free.
 *
 * Speech is a list of numbers of the original, each with the frames until the next one.
 * The sounds behind the numbers are our own (tools/speech.py), one sample a line. */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>

#include "copper/copper.h"
#include "irq/irq.h"
#include "game.h"

#define DAC_REG    0x2D         /* DACs A and D */
#define LINES_MAX  320
#define AHEAD      8            /* lines from the beam to the first new level */
#define SILENCE    0x80
#define LOUD       48           /* the speaker on, above silence */

/* `count` changes of the speaker, with `period` T-states between two. */
typedef struct {
    uint16_t count;
    uint16_t period;
} wave_t;

#define QUEUE 64                /* a power of 2 */

static wave_t queue[QUEUE];
static volatile uint8_t queue_in, queue_out;

static const uint8_t *volatile notes;

static wave_t now;
static uint8_t level;
static uint16_t edge;           /* T-states to the next change */
static uint8_t idle = 1;        /* the speaker does nothing */
static uint8_t silent = 2;      /* frames of silence that the copper has: 2 is enough */

/* The copper's list: for each line a wait, and a move to the DAC with the level in the
 * last of its 4 bytes. It is in PAGE_COPPER, in MMU3. */
#define LIST ((uint8_t *)0x6000)
static uint8_t made[LINES_MAX];
static uint16_t lines;
static uint8_t line_t;          /* a line's part of frame_t */
static uint8_t whole = SILENCE; /* the level of a line in which nothing changes */

static uint16_t line_now(void)
{
    uint8_t high, low;

    /* the two bytes can change between two reads */
    do {
        high = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H);
        low = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
    } while (high != ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H));
    return (uint16_t)(high & 1) << 8 | low;
}

/* --- tunes: pairs of a length in tenths of a second and semitones from middle C -------- */

/* T-states of half a wave, for middle C and the notes up to the next C */
static const uint16_t halves[12] = {
    6689, 6314, 5959, 5625, 5309, 5011, 4730, 4464, 4214, 3977, 3754, 3543
};

/* The next note. Returns 0 when there is none. */
static uint8_t note_next(void)
{
    const uint8_t *p = notes;
    uint8_t n, t;

    if (!p)
        return 0;
    t = p[0];
    if (!t) {
        notes = 0;
        return 0;
    }
    n = p[1];
    notes = p + 2;
    now.period = halves[n % 12];
    for (n /= 12; n; --n)
        now.period >>= 1;
    now.count = (uint16_t)(350000UL * t / now.period);
    edge = 14000;               /* the ROM works out each note first */
    level = 0;
    return 1;
}

/* --- the interrupt --------------------------------------------------------------------- */

static void next_edge(void)
{
    if (now.count) {
        level ^= 1;
        --now.count;
        edge = now.period;
        return;
    }
    if (queue_out != queue_in) {
        now = queue[queue_out & (QUEUE - 1)];
        ++queue_out;
        edge = 1;
        return;
    }
    if (note_next())
        return;
    level = 0;
    idle = 1;
    edge = 0x7FFF;              /* 32767 T-states: half a frame. It comes back here */
}

static uint8_t *make_to;
static uint16_t make_count;

/* A line in which the speaker changes. */
static uint8_t line_split(void)
{
    uint8_t room = line_t, on = 0;

    while (edge <= room) {
        if (level)
            on += (uint8_t)edge;
        room -= (uint8_t)edge;
        next_edge();
    }
    edge -= room;
    if (level)
        on += room;
    whole = level ? SILENCE + LOUD : SILENCE;
    return SILENCE + (uint8_t)((uint16_t)on * LOUD / line_t);
}

/* The levels of make_count lines, to make_to. */
static void levels_make(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,(_make_count)
    ld de,(_make_to)
    ld hl,(_edge)
levels_line:
    ld a,(_line_t)
    inc h
    dec h
    jr nz,levels_whole
    cp l
    jr nc,levels_split
levels_whole:
    neg
    add a,l
    ld l,a
    jr c,levels_store
    dec h
levels_store:
    ld a,(_whole)
levels_next:
    ld (de),a
    inc de
    dec bc
    ld a,b
    or c
    jr nz,levels_line
    ld (_edge),hl
    ld (_make_to),de
    ret
levels_split:
    ld (_edge),hl
    push bc
    push de
    call _line_split
    ld a,l
    pop de
    pop bc
    ld hl,(_edge)
    jr levels_next
__endasm;
}
/* The same in C:
static void levels_make(void)
{
    for (; make_count; --make_count, ++make_to)
        if (edge > line_t) {
            edge -= line_t;
            *make_to = whole;
        } else
            *make_to = line_split();
}
 */

/* --- speech ----------------------------------------------------------------------------- */

volatile uint8_t speaks;        /* frames to the next number, or 0 for silence */
static const uint8_t *words;    /* in the original: MMU2 */
static uint8_t voice_page;
static const uint8_t *voice;    /* in MMU3 */
static uint16_t voice_left;
static uint8_t clock50;

/* The original's interrupt, 50 times a second. */
static void speech_step(void)
{
    uint8_t *p, slot3, w;

    if (!speaks || --speaks)
        return;
    speaks = *words++;
    if (speaks == 0xFF) {
        speaks = 0;
        return;
    }
    w = *words++;
    slot3 = ZXN_READ_REG(REG_MMU3);
    ZXN_NEXTREGA(REG_MMU3, PAGE_SPEECH);
    p = LIST + 5 * (uint16_t)w;
    voice_page = PAGE_SPEECH + p[0];
    voice = LIST + *(uint16_t *)(p + 1);
    voice_left = *(uint16_t *)(p + 3);
    ZXN_NEXTREGA(REG_MMU3, slot3);
}

static uint16_t add_count;
static uint8_t *add_to;

/* Adds add_count samples from `from` to the levels at add_to. */
static void levels_add(const uint8_t *from) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)from;
__asm
    ld de,(_add_to)
    ld bc,(_add_count)
levels_sum:
    ld a,(de)
    add a,(hl)
    ld (de),a
    inc hl
    inc de
    dec bc
    ld a,b
    or c
    jr nz,levels_sum
    ret
__endasm;
}
/* The same in C:
static void levels_add(const uint8_t *from)
{
    for (; add_count; --add_count)
        *add_to++ += *from++;
}
 */

static void speech_mix(void)
{
    uint16_t room = lines, n;

    add_to = made;
    while (voice_left && room) {
        n = 0x8000 - (uint16_t)voice;
        if (n > voice_left)
            n = voice_left;
        if (n > room)
            n = room;
        ZXN_NEXTREGA(REG_MMU3, voice_page);
        add_count = n;
        levels_add(voice);
        add_to += n;
        room -= n;
        voice_left -= n;
        voice += n;
        if (voice == (const uint8_t *)0x8000) {
            voice = LIST;
            ++voice_page;
        }
    }
}

/* --- to the copper ----------------------------------------------------------------------- */

static uint8_t *send_to;
static uint16_t send_count;

/* Puts send_count levels from `from` in the list at send_to, and sends these lines of it
 * to the copper, from the place that is set. */
static void levels_send(const uint8_t *from) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)from;
__asm
    ld bc,0x243B
    ld a,0x60                 ; the copper data, with a step after each byte
    out (c),a
    inc b
    ld de,(_send_count)
    ld a,d
    or e
    ret z
    push de
    ld de,(_send_to)
    ex (sp),hl                ; hl: the count, then the source on the stack
    ex de,hl                  ; de: the count, hl: the list
levels_out:
    ex (sp),hl
    ld a,(hl)
    inc hl
    ex (sp),hl
    outinb
    outinb
    outinb
    ld (hl),a
    outinb
    dec de
    ld a,d
    or e
    jr nz,levels_out
    pop hl
    ret
__endasm;
}
/* The same in C:
static void levels_send(const uint8_t *from)
{
    uint16_t n;
    uint8_t i;

    for (n = send_count; n; --n) {
        send_to[3] = *from++;
        for (i = 4; i; --i)
            ZXN_NEXTREGA(REG_COPPER_DATA, *send_to++);
    }
}
 */

static void send_from(uint16_t line, uint16_t n, const uint8_t *from)
{
    uint16_t at = line << 2;

    ZXN_NEXTREGA(REG_COPPER_CONTROL_H, 0xC0 | (uint8_t)(at >> 8));
    ZXN_NEXTREGA(REG_COPPER_CONTROL_L, (uint8_t)at);
    send_to = LIST + at;
    send_count = n;
    levels_send(from);
}

void sound_frame(void)
{
    uint16_t line;
    uint8_t slot2 = ZXN_READ_REG(REG_MMU2), slot3 = ZXN_READ_REG(REG_MMU3);

    ZXN_NEXTREGA(REG_MMU2, PAGE_ORIG + 2);
    clock50 += lines < 290 ? 213 : 0;           /* 50 of 60 */
    if (lines >= 290 || clock50 < 213)
        speech_step();
    if (idle && (notes || queue_in != queue_out)) {
        idle = 0;
        edge = 1;
    }
    if (idle && !voice_left) {
        if (silent == 2)
            goto done;
        ++silent;
    } else
        silent = 0;
    if (idle)
        edge = 0x7FFF;
    make_to = made;
    make_count = lines;
    /* the tunes are in pages 0 and 1 of the original: MMU0 and MMU1 never change */
    levels_make();
    speech_mix();
    line = line_now() + AHEAD;
    if (line >= lines)
        line = 0;
    ZXN_NEXTREGA(REG_MMU3, PAGE_COPPER);
    send_from(line, lines - line, made);
    if (line)
        send_from(0, line, made + (lines - line));
done:
    ZXN_NEXTREGA(REG_MMU2, slot2);
    ZXN_NEXTREGA(REG_MMU3, slot3);
}

void sound_start(void)
{
    uint16_t *pair = (uint16_t *)LIST;
    uint16_t n, last = 0;

    sp_scanline_wait(1);
    for (;;) {
        n = line_now();
        if (n < last)
            break;
        last = n;
    }
    lines = last + 1;
    if (lines > LINES_MAX)
        lines = LINES_MAX;
    frame_t = lines < 290 ? 58333UL : 70000UL;  /* 1/60 or 1/50 of a second */
    line_t = (uint8_t)(frame_t / lines);
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);
    sp_copper_mode(SP_COPPER_STOP);
    ZXN_NEXTREGA(REG_MMU3, PAGE_COPPER);
    for (n = 0; n != lines; ++n, pair += 2) {
        pair[0] = SP_COPPER_WAIT(n, 0);
        pair[1] = SP_COPPER_MOVE(DAC_REG, SILENCE);
    }
    sp_copper_load(0, (uint16_t *)LIST, lines << 1);
    n = SP_COPPER_HALT;
    sp_copper_load(lines << 1, &n, 1);
    edge = 0x7FFF;
    sp_copper_mode(SP_COPPER_FRAME);
}

/* --- what the game asks for --------------------------------------------------------------- */

void sound_stop(void)
{
    queue_out = queue_in;
    notes = 0;
    now.count = 0;
}

void beep(uint8_t pitch, uint8_t length)
{
    wave_t *w = &queue[queue_in & (QUEUE - 1)];

    if ((uint8_t)(queue_in - queue_out) == QUEUE)
        return;
    w->count = (uint16_t)length << 1;
    w->period = 13 * (uint16_t)pitch + 24;
    ++queue_in;
}

void tune(uint16_t address)
{
    notes = ORIG(address);
}

uint8_t tune_plays(void)
{
    return notes || !idle;
}

/* The table of the sentences, from number 1. */
#define SENTENCES 0xC8C6

void say(uint8_t sentence)
{
    if (speaks)
        return;
    words = ORIG(*(uint16_t *)ORIG(SENTENCES + 2 * (uint16_t)sentence));
    speaks = 1;
}

void say_one_of(uint16_t table)
{
    say(*ORIG(table + (ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L) & 7)));
}
