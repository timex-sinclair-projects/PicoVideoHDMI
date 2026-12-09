// Host test: every fast HDMI packet function matches its reference.
// cc -std=c11 -O2 -Wall -o /tmp/test_fast test/test_fast.c && /tmp/test_fast
#include <stdio.h>
#include <stdlib.h>
#define __not_in_flash(x)
#include "../tsVidHdmiAudio/dvi_frame.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails++ < 10) { printf("FAIL %d: ", __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } } while (0)

int main(void)
{
    hdmi_fast_init();
    srand(1);
    for (int t = 0; t < 100000; t++) {
        hdmi_packet_t p;
        uint8_t *raw = (uint8_t *)&p;
        for (unsigned i = 0; i < sizeof p; i++)
            raw[i] = (uint8_t)rand();
        unsigned n = 1 + rand() % 7;
        CHECK(hdmi_bch(raw, n) == hdmi_bch_fast(raw, n), "bch");
        for (unsigned hv = 0; hv < 4; hv++) {
            uint32_t a[36], b[36];
            hdmi_island_encode(a, &p, hv);
            hdmi_island_encode_fast(b, &p, hv);
            for (int i = 0; i < 36; i++)
                CHECK(a[i] == b[i], "island hv %u word %d: %08x vs %08x", hv, i, a[i], b[i]);
        }
        int16_t lr[4][2];
        for (int i = 0; i < 4; i++)
            lr[i][0] = (int16_t)rand(), lr[i][1] = (int16_t)rand();
        unsigned ns = 1 + rand() % 4, frame = rand() % 192;
        hdmi_packet_t r, f;
        hdmi_packet_audio(&r, lr, ns, frame);
        hdmi_packet_audio_fast(&f, lr, ns, frame);
        CHECK(memcmp(&r, &f, sizeof r) == 0, "audio packet n %u frame %u", ns, frame);
    }
    // The copy-based line builder gives the same slot as the encoding one, every line.
    for (unsigned line = 0; line < V_TOTAL; line++) {
        hdmi_packet_t p;
        hdmi_packet_acr(&p, 6144, 25200);
        bool vsync = line >= V_FRONT && line < V_FRONT + V_SYNC;
        uint32_t isl[36], a[HDMI_SLOT_WORDS] = {0}, b[HDMI_SLOT_WORDS] = {0};
        hdmi_island_encode_fast(isl, &p, vsync ? 0 : 2);
        unsigned na = hdmi_line_build(a, line, &p), nb = hdmi_line_build_island(b, line, isl);
        CHECK(na == nb && memcmp(a, b, sizeof a) == 0, "line %u slot differs", line);
    }
    printf(fails ? "%d FAILURES\n" : "all fast packet functions match the reference\n", fails);
    return fails != 0;
}
