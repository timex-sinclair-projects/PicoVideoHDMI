// Host test for ay.h: pitches, envelope shapes, noise and the mixer.
// cc -std=c11 -O2 -Wall -o /tmp/test_ay test/test_ay.c && /tmp/test_ay
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdbool.h>
#include "../tsVidHdmiAudio/ay.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

#define AY_CLOCK 1764000.0

// Rising crossings of the midpoint in one second of 48 kHz samples.
static double tone_hz(unsigned period)
{
    ay_t ay;
    ay_reset(&ay);
    ay_write(&ay, 7, 0x3e);           // tone A only
    ay_write(&ay, 8, 15);
    ay_write(&ay, 0, period & 0xff);
    ay_write(&ay, 1, period >> 8);
    unsigned rises = 0, prev = 0;
    for (int i = 0; i < 48000; i++) {
        unsigned s = ay_sample(&ay) > 5000;
        rises += s && !prev;
        prev = s;
    }
    return rises;
}

// The envelope level at each envelope step for a shape, read straight from the state.
static void env_trace(unsigned shape, int *out, int n)
{
    ay_t ay;
    ay_reset(&ay);
    ay_write(&ay, 11, 1);
    ay_write(&ay, 12, 0);
    ay_write(&ay, 13, shape);
    for (int i = 0; i < n; i++) {
        out[i] = ay.env_count ^ ay.env_attack;
        ay_step(&ay);                 // two steps make one envelope step at EP = 1
        ay_step(&ay);
    }
}

int main(void)
{
    // Tone: clock / (16 x TP).
    unsigned periods[] = {1000, 256, 100, 40};
    for (unsigned i = 0; i < 4; i++) {
        double want = AY_CLOCK / (16.0 * periods[i]), got = tone_hz(periods[i]);
        CHECK(fabs(got - want) <= 1.5, "period %u: %.1f Hz, want %.1f", periods[i], got, want);
    }

    // Envelopes, 48 steps (three cycles of 16).
    int e[48];
    for (unsigned shape = 0; shape < 16; shape++) {
        env_trace(shape, e, 48);
        bool att = shape & 4;
        // The first cycle ramps one way.
        for (int i = 0; i < 16; i++)
            CHECK(e[i] == (att ? i : 15 - i), "shape %u step %d = %d", shape, i, e[i]);
        int after2 = e[16], after3 = e[32];
        bool cont = shape & 8, alt = shape & 2, hold = shape & 1;
        if (!cont) {
            CHECK(after2 == 0 && after3 == 0 && e[47] == 0, "shape %u should end at 0", shape);
        } else if (hold) {
            int want = alt ? (att ? 0 : 15) : (att ? 15 : 0);
            CHECK(after2 == want && e[47] == want, "shape %u should hold %d, got %d", shape, want, after2);
        } else if (alt) {
            for (int i = 0; i < 16; i++)
                CHECK(e[16 + i] == (att ? 15 - i : i), "shape %u cycle 2 step %d = %d", shape, i, e[16 + i]);
        } else {
            for (int i = 0; i < 16; i++)
                CHECK(e[16 + i] == e[i], "shape %u should repeat", shape);
        }
    }

    // Envelope speed: shape 8 at EP = 100 repeats at clock / (256 x 100) = 68.9 Hz.
    {
        ay_t ay;
        ay_reset(&ay);
        ay_write(&ay, 7, 0x3f);       // no tone or noise: a channel just plays its level
        ay_write(&ay, 8, 0x10);
        ay_write(&ay, 11, 100);
        ay_write(&ay, 13, 8);
        unsigned jumps = 0, prev = ay_sample(&ay);
        for (int i = 0; i < 48000; i++) {
            unsigned s = ay_sample(&ay);
            jumps += s > 9000 && prev <= 9000;   // the jump back to the top (level 15)
            prev = s;
        }
        CHECK(abs((int)jumps - 69) <= 1, "envelope cycles/s %u, want 69", jumps);
    }

    // Noise: noisy (lots of different values), and silent when the mixer shuts it off.
    {
        ay_t ay;
        ay_reset(&ay);
        ay_write(&ay, 7, 0x37);       // noise A only
        ay_write(&ay, 8, 15);
        ay_write(&ay, 6, 5);
        unsigned changes = 0, prev = 0;
        for (int i = 0; i < 48000; i++) {
            unsigned s = ay_sample(&ay);
            changes += s != prev;
            prev = s;
        }
        CHECK(changes > 5000, "noise changed only %u times", changes);
        ay_write(&ay, 8, 0);
        CHECK(ay_sample(&ay) == 0, "volume 0 is silent");
    }

    // Mixer all off: a channel outputs its volume level steadily (sample playback).
    {
        ay_t ay;
        ay_reset(&ay);
        ay_write(&ay, 7, 0x3f);
        ay_write(&ay, 9, 12);
        CHECK(ay_sample(&ay) == ay_dac[12], "steady level %u", (unsigned)ay_sample(&ay));
    }

    printf(fails ? "%d FAILURES\n" : "AY: pitches, envelopes, noise and mixer all check out\n", fails);
    return fails != 0;
}
