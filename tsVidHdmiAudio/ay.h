// SPDX-License-Identifier: MIT
// AY-3-8912 emulation for the TS2068's sound chip. No hardware access in here, so
// test/test_ay.c runs it on the host.
//
// The 2068 clocks its AY at 1.764 MHz (the Z80's 3.528 MHz halved). The chip's counters
// step at that clock divided by 8, 220.5 kHz, and this emulator does too:
//   - each tone channel flips its square wave every TP steps, so it sounds at
//     clock / (16 x TP);
//   - noise and the envelope step every other time: the noise shift register shifts
//     every NP of those, and the envelope moves one of its 16 levels every EP of them;
//   - a period of 0 acts as 1, as on the chip.
// Each 48 kHz sample is the average of the 220.5 kHz steps inside it: 147/32 of them,
// so 4 or 5. Averaging, rather than taking one step in five, keeps high notes from
// folding back as harsh lower tones.
// Levels use the AY's 16-step DAC curve (about 3 dB a step), as measured for the
// ayumi emulator.
#pragma once

#include <stdint.h>

#define AY_STEPS_PER_SAMPLE_X32 147   // 220500 / 48000 = 147 / 32, exactly

// Where the tables go. The firmware puts them in RAM, as flash reads inside the video
// interrupt could stall it.
#ifndef AY_TABLE
#define AY_TABLE
#endif

// State is in 32-bit fields, and the registers are decoded into periods, a mixer mask
// and levels when they're written, so a step does no byte loads or decoding. (Writes
// through bytes can alias anything, which made the compiler reload all the state on
// every step: about four times slower.)
typedef struct {
    uint8_t r[16];                    // the registers as written, masked
    uint32_t tone_p[3], noise_p, env_p;   // periods, 0 read as 1
    uint32_t mix;                     // register 7
    uint32_t vol[3];                  // DAC level, or AY_ENV to follow the envelope
    uint32_t tone_cnt[3], tone_out;   // tone_out: bit c is channel c's square wave
    uint32_t noise_cnt, lfsr, noise_out;
    uint32_t env_cnt, env_attack;     // env_attack: 0 or 15, XORed with env_count
    int32_t env_count;                // 15 down to 0 through each cycle
    uint32_t env_hold, env_alt, env_holding;
    uint32_t half;                    // which half-rate step comes next
    uint32_t frac;                    // in 1/32 of a step
} ay_t;

#define AY_ENV 0xffffffffu

// DAC levels, 0 to 10000.
static const uint16_t AY_TABLE ay_dac[16] = {
    0, 100, 145, 211, 307, 455, 645, 1074, 1266, 2050, 2922, 3728, 4925, 6353, 8056, 10000,
};

static inline unsigned ay_period(unsigned lo, unsigned hi)
{
    unsigned p = hi << 8 | lo;
    return p ? p : 1;
}

static inline void ay_reset(ay_t *ay)
{
    for (unsigned i = 0; i < sizeof *ay; i++)
        ((uint8_t *)ay)[i] = 0;
    for (unsigned c = 0; c < 3; c++)
        ay->tone_p[c] = 1;
    ay->noise_p = ay->env_p = 1;
    ay->lfsr = 1;
    ay->env_hold = 1;
    ay->env_holding = 1;
}

static inline void ay_write(ay_t *ay, unsigned reg, unsigned v)
{
    static const uint8_t AY_TABLE mask[16] = {0xff, 0x0f, 0xff, 0x0f, 0xff, 0x0f, 0x1f, 0xff,
                                              0x1f, 0x1f, 0x1f, 0xff, 0xff, 0x0f, 0xff, 0xff};
    if (reg > 15)
        return;                       // the chip ignores a select above 15
    v &= mask[reg];
    ay->r[reg] = (uint8_t)v;
    switch (reg) {
    case 0: case 1: case 2: case 3: case 4: case 5:
        ay->tone_p[reg / 2] = ay_period(ay->r[reg & ~1u], ay->r[reg | 1]);
        break;
    case 6:
        ay->noise_p = v ? v : 1;
        break;
    case 7:
        ay->mix = v;
        break;
    case 8: case 9: case 10:
        ay->vol[reg - 8] = (v & 0x10) ? AY_ENV : ay_dac[v & 15];
        break;
    case 11: case 12:
        ay->env_p = ay_period(ay->r[11], ay->r[12]);
        break;
    case 13:
        // A write to the shape register restarts the envelope.
        ay->env_attack = (v & 4) ? 15 : 0;
        if (v & 8) {                  // CONTINUE: the shape's own HOLD and ALTERNATE
            ay->env_hold = v & 1;
            ay->env_alt = (v >> 1) & 1;
        } else {                      // one cycle, then 0 and stay there
            ay->env_hold = 1;
            ay->env_alt = ay->env_attack ? 1 : 0;
        }
        ay->env_count = 15;
        ay->env_cnt = 0;
        ay->env_holding = 0;
        break;
    }
}

// The envelope's level now, 0 to 15.
static inline unsigned ay_env_level(const ay_t *ay)
{
    return (unsigned)ay->env_count ^ ay->env_attack;
}

// One step at clock / 8. Returns the sum of the three channels' levels.
static inline uint32_t ay_step(ay_t *ay)
{
    for (unsigned c = 0; c < 3; c++) {
        if (++ay->tone_cnt[c] >= ay->tone_p[c]) {
            ay->tone_cnt[c] = 0;
            ay->tone_out ^= 1u << c;
        }
    }
    ay->half ^= 1;
    if (!ay->half) {
        if (++ay->noise_cnt >= ay->noise_p) {
            ay->noise_cnt = 0;
            uint32_t bit = (ay->lfsr ^ (ay->lfsr >> 3)) & 1;
            ay->lfsr = (ay->lfsr >> 1) | (bit << 16);
            ay->noise_out = ay->lfsr & 1 ? 7 : 0;
        }
        if (++ay->env_cnt >= ay->env_p) {
            ay->env_cnt = 0;
            if (!ay->env_holding && --ay->env_count < 0) {
                if (ay->env_alt)
                    ay->env_attack ^= 15;
                if (ay->env_hold) {
                    ay->env_holding = 1;
                    ay->env_count = 0;
                } else {
                    ay->env_count = 15;
                }
            }
        }
    }
    // Bit c of on: channel c sounds now. A disabled tone or noise counts as high.
    uint32_t on = (ay->tone_out | ay->mix) & (ay->noise_out | (ay->mix >> 3)) & 7;
    uint32_t sum = 0;
    for (unsigned c = 0; c < 3; c++) {
        if (on & (1u << c)) {
            uint32_t v = ay->vol[c];
            sum += v == AY_ENV ? ay_dac[ay_env_level(ay)] : v;
        }
    }
    return sum;
}

// One 48 kHz sample: the average of the steps inside it, 0 to 30000.
static inline uint32_t ay_sample(ay_t *ay)
{
    unsigned f = ay->frac + AY_STEPS_PER_SAMPLE_X32;
    unsigned n = f >> 5;
    ay->frac = (uint8_t)(f & 31);
    uint32_t acc = 0;
    for (unsigned i = 0; i < n; i++)
        acc += ay_step(ay);
    return acc / n;
}
