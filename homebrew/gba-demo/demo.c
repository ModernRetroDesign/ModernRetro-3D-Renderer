/* SPDX-License-Identifier: MIT */
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

#define MMIO16(address) (*(volatile u16 *)(address))
#define MMIO32(address) (*(volatile u32 *)(address))
#define DISPLAY MMIO16(0x04000000)
#define BG0 MMIO16(0x04000008)
#define BG2 MMIO16(0x0400000c)
#define VCOUNT MMIO16(0x04000006)
#define JOYPAD MMIO16(0x04000130)
#define VRAM ((volatile u16 *)0x06000000)
#define PALETTE ((volatile u16 *)0x05000000)
#define OAM ((volatile u16 *)0x07000000)

enum {
    Tick = 8, PX = 11, PY, VX, VY, Facing, Action, Health, Grounded,
    EX = 21, EVX = 23, Scroll = 26, Crystal = 29, Event = 32, Sequence, CommitLo, CommitHi,
    KeyA = 1, KeySelect = 4, KeyRight = 16, KeyLeft = 32
};

__attribute__((section(".telemetry"))) volatile u8 State[36];
extern const u16 bg_tiles[], level_map[], affine_tiles[], affine_map[];
static const u16 palette[16] = {0,0x68a6,0x1400,0x54c4,0x16bd,0x3a9f,0x51df,0x7fff,0x5ec8,0x43e2};
static const u8 initial[36] = {
    'M','R','R','7',1,36,4,1,0,0,1,28,144,0,0,0,0,3,1,1,2,158,144,1,1,1,0,0,3,1,114,109,0,0,0,0
};

static void copy(volatile u16 *destination, const u16 *source, unsigned words) {
    for (unsigned i = 0; i < words; ++i) { destination[i] = source[i]; }
}

static void sprite(unsigned slot, int x, int y, unsigned tile, unsigned priority, int flip) {
    volatile u16 *attribute = OAM + slot * 4;
    attribute[0] = (u16)y & 255;
    attribute[1] = ((u16)x & 511) | (flip ? 0x1000 : 0);
    attribute[2] = (u16)(tile | priority << 10);
}

static void draw(void) {
    const int scroll = State[Scroll];
    const unsigned phase = (State[Tick] >> 3) & 1;
    sprite(0, State[PX] - scroll - 4, State[PY] - 8, 5 + phase, 0, State[Facing]);
    sprite(1, State[EX] - scroll - 4, 136, 7 + phase, 1, (int8_t)State[EVX] < 0);
    if (State[Crystal] && scroll <= 110) { sprite(2, 110 - scroll, 101, 9, 0, 0); }
    else { OAM[8] = 0x200; }
    MMIO16(0x04000010) = (u16)scroll;
    MMIO16(0x04000012) = 0;
    MMIO32(0x04000028) = (u32)scroll << 7;
    MMIO32(0x0400002c) = 0;
}

static void graphics(void) {
    DISPLAY = 0x0080;
    copy(VRAM, bg_tiles, 160);
    copy(VRAM + 0x8000 / 2, level_map, 1024);
    copy(VRAM + 0x4000 / 2, affine_tiles, 320);
    copy(VRAM + 0x9000 / 2, affine_map, 512);
    copy(VRAM + 0x10000 / 2, bg_tiles, 160);
    copy(PALETTE, palette, 16);
    copy(PALETTE + 256, palette, 16);
    BG0 = 0x1001;           /* Text, 4bpp, screen block 16, priority 1. */
    BG2 = 0x7207;           /* Affine, char block 1, screen block 18, 32x32, wrap, priority 3. */
    MMIO16(0x04000020) = 0x100;
    MMIO16(0x04000022) = (u16)-24;
    MMIO16(0x04000024) = 16;
    MMIO16(0x04000026) = 0x100;
    MMIO16(0x04000050) = 0;
    for (unsigned i = 0; i < 128; ++i) { OAM[i * 4] = 0x200; }
    OAM[12] = 48 | 0x100;   /* An affine marker with no gameplay identity. */
    OAM[13] = 188;
    OAM[14] = 9 | (3 << 10);
    OAM[3] = 0x100;
    OAM[7] = 48;
    OAM[11] = (u16)-48;
    OAM[15] = 0x100;
    draw();
    DISPLAY = 0x1541;
}

static void bitmap(void) {
    DISPLAY = 0x0080;
    for (unsigned y = 0; y < 160; ++y) {
        for (unsigned x = 0; x < 240; ++x) {
            VRAM[y * 240 + x] = x < 80 ? 0x001f : x < 160 ? 0x03e0 : 0x7c00;
        }
    }
    MMIO16(0x04000020) = 0x100;
    MMIO16(0x04000022) = 0;
    MMIO16(0x04000024) = 0;
    MMIO16(0x04000026) = 0x100;
    MMIO32(0x04000028) = 0;
    MMIO32(0x0400002c) = 0;
    DISPLAY = 0x0403;
}

static void tone(unsigned pitch) {
    MMIO16(0x04000068) = 0xc282;
    MMIO16(0x0400006c) = (u16)(0xc000 | pitch);
}

static void player(unsigned keys, unsigned pressed) {
    int x = State[PX], y = State[PY];
    int vx = 0, vy = (int8_t)State[VY];
    const unsigned direction = keys & (KeyRight | KeyLeft);
    if (direction == KeyRight && x < 244) { vx = 2; State[Facing] = 0; }
    if (direction == KeyLeft && x > 12) { vx = -2; State[Facing] = 1; }
    x += vx;
    const int wasGrounded = State[Grounded];
    if ((pressed & KeyA) && wasGrounded) { vy = -10; tone(1540); }
    if (vy < 7) { ++vy; }
    const int oldY = y;
    y += vy;
    const int deck = oldY <= 112 && x >= 80 && x < 144;
    const int surface = deck ? 112 : 144;
    int action, grounded = 0;
    if (vy >= 0 && y >= surface) {
        y = surface;
        vy = 0;
        grounded = 1;
        action = wasGrounded ? (vx != 0) : 4;
    } else { action = vy < 0 ? 2 : 3; }
    State[PX] = (u8)x;
    State[PY] = (u8)y;
    State[VX] = (u8)vx;
    State[VY] = (u8)vy;
    State[Grounded] = (u8)grounded;
    State[Action] = (u8)action;
    State[Scroll] = x > 96 ? (u8)(x - 96) : 0;
    if (State[Crystal] && x >= 107 && x < 122 && y >= 100 && y < 114) {
        State[Crystal] = 0;
        State[Event] = 1;
        ++State[Sequence];
        tone(1784);
    }
}

void relay_main(void) {
    for (unsigned i = 0; i < sizeof(initial); ++i) { State[i] = initial[i]; }
    MMIO16(0x04000208) = 0; /* No BIOS interrupt services. */
    MMIO16(0x04000084) = 0x80;
    MMIO16(0x04000080) = 0x2277;
    MMIO16(0x04000082) = 2;
    graphics();
    unsigned previous = 0;
    int diagnostics = 0;
    while (1) {
        while (VCOUNT >= 160) {}
        while (VCOUNT < 160) {}
        const unsigned keys = (unsigned)~JOYPAD & 1023;
        const unsigned pressed = keys & ~previous;
        previous = keys;
        if (keys & KeySelect) {
            if (!diagnostics) { bitmap(); diagnostics = 1; }
            continue;
        }
        if (diagnostics) { graphics(); diagnostics = 0; }
        if (++State[Tick] == 0) { ++State[Tick + 1]; }
        player(keys, pressed);
        const int x = State[EX] + (int8_t)State[EVX];
        State[EX] = (u8)x;
        if (x == 216 || x == 152) { State[EVX] = (u8)-(int8_t)State[EVX]; }
        draw();
        State[CommitLo] = State[Tick];
        State[CommitHi] = State[Tick + 1];
    }
}
