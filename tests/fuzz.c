/* Every effect, theme and style at awkward sizes, with random keys, clicks and resizes.
 * Build with sanitizers: make fuzz */
#define COOL_S_LIB
#include "../src/cool-s.c"

int main(void) {
    static const int SZ[][2] = { { 1, 1 }, { 2, 1 }, { 1, 40 }, { 9, 4 }, { 80, 24 }, { 300, 5 }, { 400, 160 }, { 37, 91 } };
    static const int DEPTH[] = { 0, 16, 256, 1 << 24 };
    long frames = 0;
    cs_boot(80, 24, 1);
    for (int z = 0; z < COUNT(SZ); z++)
        for (int fx = 0; fx < N_FX; fx++) {
            cs_resize(SZ[z][0], SZ[z][1]);
            O.colors = DEPTH[(fx + z) % 4]; O.utf8 = z & 1; O.solid = fx & 1;
            cs_style(fx % N_STYLES); cs_theme((fx + z) % N_THEMES);
            cs_play(fx, 0);
            int n = z == 6 ? 60 : 260;
            for (int i = 0; i < n; i++, frames++) {
                cs_frame(.06f);
                if (i % 40 == 39) { cs_pointer(rnds() * 200, rnds() * 90, 1); cs_pointer(rnd() * 80, rnd() * 24, 1); cs_pointer(0, 0, 0); }
                for (int k = 0; k < W * H; k++)
                    if (scr[k].ch < 32 || (scr[k].ch > 126 && scr[k].ch < 0x2580) || scr[k].ch > 0x28ff) { fprintf(stderr, "bad cell %x in %s\n", scr[k].ch, FX[fx].name); return 1; }
            }
        }
    for (int i = 0; i < 6000; i++, frames++) {
        if (!rndi(9)) app_key(" ntTsrdbf+-?h"[rndi(13)]);
        if (!rndi(60)) cs_resize(1 + rndi(160), 1 + rndi(60));
        if (!rndi(300)) cs_learn();
        if (!rndi(300)) cs_show();
        cs_frame(rnd() * .12f);
    }
    printf("fuzz: %ld frames, no complaints\n", frames);
    return 0;
}
