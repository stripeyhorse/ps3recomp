/* BC1/BC2/BC3 (DXT1/23/45) to RGBA8, for a GPU that cannot sample them: the iOS Simulator's. */
#ifndef RSX_BC_DECODE_H
#define RSX_BC_DECODE_H

#include <stdint.h>
#include <string.h>

static inline void rsx_bc_color(const uint8_t* b, int bc1, uint8_t px[16][4])
{
    const uint32_t c[2] = { b[0] | (uint32_t)b[1] << 8, b[2] | (uint32_t)b[3] << 8 };
    uint8_t pal[4][4];
    for (int i = 0; i < 2; i++) {
        const uint32_t r = c[i] >> 11, g = (c[i] >> 5) & 63u, bl = c[i] & 31u;
        pal[i][0] = (uint8_t)(r << 3 | r >> 2);
        pal[i][1] = (uint8_t)(g << 2 | g >> 4);
        pal[i][2] = (uint8_t)(bl << 3 | bl >> 2);
        pal[i][3] = 255;
    }
    const int four = !bc1 || c[0] > c[1];
    for (int k = 0; k < 3; k++) {
        const int p = pal[0][k], q = pal[1][k];
        pal[2][k] = (uint8_t)(four ? (2 * p + q + 1) / 3 : (p + q + 1) / 2);
        pal[3][k] = (uint8_t)(four ? (p + 2 * q + 1) / 3 : 0);
    }
    pal[2][3] = 255;
    pal[3][3] = four ? 255 : 0;
    const uint32_t bits = b[4] | (uint32_t)b[5] << 8 | (uint32_t)b[6] << 16 | (uint32_t)b[7] << 24;
    for (int i = 0; i < 16; i++) memcpy(px[i], pal[(bits >> (2 * i)) & 3u], 4);
}

/* `bc` is 1, 2 or 3. `src` holds rows of 4x4 blocks `src_row` bytes apart; `dst` takes w*h texels,
 * tightly packed. */
static inline void rsx_bc_decode(uint8_t* dst, const uint8_t* src, uint32_t src_row,
                                 uint32_t w, uint32_t h, int bc)
{
    const uint32_t block = bc == 1 ? 8u : 16u;
    for (uint32_t by = 0; by < h; by += 4)
        for (uint32_t bx = 0; bx < w; bx += 4) {
            const uint8_t* b = src + (size_t)(by / 4) * src_row + (size_t)(bx / 4) * block;
            uint8_t px[16][4];
            rsx_bc_color(bc == 1 ? b : b + 8, bc == 1, px);
            if (bc == 2) {
                for (int i = 0; i < 16; i++) px[i][3] = (uint8_t)(((b[i / 2] >> (4 * (i & 1))) & 15) * 17);
            } else if (bc == 3) {
                const int a0 = b[0], a1 = b[1];
                uint64_t bits = 0;
                uint8_t pal[8] = { (uint8_t)a0, (uint8_t)a1, 0, 0, 0, 0, 0, 255 };
                for (int i = 0; i < 6; i++) bits |= (uint64_t)b[2 + i] << (8 * i);
                if (a0 > a1) for (int i = 1; i < 7; i++) pal[i + 1] = (uint8_t)(((7 - i) * a0 + i * a1 + 3) / 7);
                else         for (int i = 1; i < 5; i++) pal[i + 1] = (uint8_t)(((5 - i) * a0 + i * a1 + 2) / 5);
                for (int i = 0; i < 16; i++) px[i][3] = pal[(bits >> (3 * i)) & 7u];
            }
            for (uint32_t y = 0; y < 4 && by + y < h; y++)
                memcpy(dst + ((size_t)(by + y) * w + bx) * 4, px[y * 4], (w - bx < 4 ? w - bx : 4) * 4);
        }
}

#endif
