/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims - Canvas (row-major RGBA, R in the low byte) -> BGR8 framebuffer turned by 90 degrees (the LCDs are portrait panels).
#pragma once
#include <cstddef>
#include <cstdint>

/// Four pixels that are above each other lie next to each other in the framebuffer: 12 bytes = 3 words, one store each.
/// In strips of 8 columns, so that the source rows stay in the cache. H is a multiple of 4, fb is word aligned.
inline void BlitRotated(const uint32_t* src, int W, int H, uint8_t* fb) {
    for (int x0 = 0; x0 < W; x0 += 8) {
        int x1 = x0 + 8 < W ? x0 + 8 : W;
        for (int y = H - 4; y >= 0; y -= 4) { // the lowest row comes first in memory
            const uint32_t* r0 = src + (size_t)(y + 3) * W;
            const uint32_t* r1 = r0 - W; const uint32_t* r2 = r1 - W; const uint32_t* r3 = r2 - W;
            for (int x = x0; x < x1; x++) {
                uint32_t a = r0[x], b = r1[x], c = r2[x], e = r3[x]; // each: R | G << 8 | B << 16
                uint32_t* d = (uint32_t*)(fb + ((size_t)x * H + (size_t)(H - 4 - y)) * 3);
                d[0] = ((a >> 16) & 0xFF) | (a & 0xFF00) | ((a & 0xFF) << 16) | ((b & 0xFF0000) << 8);
                d[1] = ((b >> 8) & 0xFF) | ((b & 0xFF) << 8) | (c & 0xFF0000) | ((c & 0xFF00) << 16);
                d[2] = (c & 0xFF) | ((e >> 8) & 0xFF00) | ((e & 0xFF00) << 8) | ((e & 0xFF) << 24);
            }
        }
    }
}
