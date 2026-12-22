/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims: the software render target that replaces MonoGame's back buffer / RenderTarget2D pairs.
// Color is RGBA8888 packed little-endian (R | G<<8 | B<<16 | A<<24, i.e. bytes R,G,B,A in memory),
// Depth is the per-pixel world depth written by the z-buffered sprite techniques of 2DWorldBatch.fx
// (smaller = closer to the camera, cleared to +inf), see utils/WorldCamera.h for the depth function.
#pragma once
#include <cstdint>
#include <vector>
#include <limits>
#include <algorithm>
#include <cstring>

namespace FSO { namespace LotView {

/// FIX(sims) SMOOTH: a plane of pixels that can be scrolled without copying it. It lives inside a slightly larger block;
/// Shift moves where the picture starts, and only when that runs out of room is it copied to the other end of the block
/// (with Slack = 0 it is a plain vector). What scrolls in holds rubbish until the caller draws it.
template <typename T> class PixelPlane {
public:
    PixelPlane() {}
    PixelPlane(const PixelPlane& o) { *this = o; }
    PixelPlane& operator=(const PixelPlane& o) {
        if (this != &o) { Store = o.Store; N = o.N; Slack = o.Slack; Phase = o.Phase; P = Store.data() + (o.P - o.Store.data()); }
        return *this;
    }
    T& operator[](size_t i) { return P[i]; }
    const T& operator[](size_t i) const { return P[i]; }
    T* data() { return P; }
    const T* data() const { return P; }
    T* begin() { return P; }
    T* end() { return P + N; }
    const T* begin() const { return P; }
    const T* end() const { return P + N; }
    size_t size() const { return N; }
    bool empty() const { return N == 0; }
    void assign(size_t n, T v) {
        Store.assign(n + (n ? Slack : 0), v);
        N = n;
        P = Store.data() + (n ? Slack * Phase / 16 : 0);
    }
    void clear() { Store.clear(); N = 0; P = nullptr; }
    void shrink_to_fit() { Store.shrink_to_fit(); }
    /// Extra elements for Shift; phase (0..16) = where the picture starts, so that several planes are not copied in the
    /// same frame. Takes effect at the next assign.
    void SetSlack(size_t elements, int phase) { Slack = elements; Phase = (size_t)phase; }
    /// new[i + by] = old[i]
    void Shift(ptrdiff_t by) {
        ptrdiff_t at = (P - Store.data()) - by, room = (ptrdiff_t)(Store.size() - N);
        if (at >= 0 && at <= room) { P = Store.data() + at; return; }
        T* to = Store.data() + (by > 0 ? room : 0); // most room in the direction we are going
        ptrdiff_t n = (ptrdiff_t)N - (by > 0 ? by : -by);
        if (n > 0) std::memmove(to + (by > 0 ? by : 0), P + (by > 0 ? 0 : -by), (size_t)n * sizeof(T));
        P = to;
    }
private:
    std::vector<T> Store;
    T* P = nullptr;
    size_t N = 0, Slack = 0, Phase = 0;
};

class Framebuffer {
public:
    int32_t Width = 0;
    int32_t Height = 0;
    PixelPlane<uint32_t> Color;
    PixelPlane<float> Depth;
    /// FSO_CPP (deferred room light): when non-empty (same size as Color), the rasterizers write unlit colour and the
    /// room id of each pixel here; the light is applied when the layer is composited (World2D), so a lighting change
    /// (time of day, a lamp switched) only re-composites instead of re-rendering every sprite.
    PixelPlane<uint16_t> Room;
    /// Room id for pixels lit by the outside colour (terrain, roofs).
    static const uint16_t OUTSIDE_LIGHT_ROOM = 65532;
    /// Clip rectangle for the rasterizers (_2DWorldBatch sprites, TriangleRaster), exclusive max. World2D uses it to
    /// redraw only the strip of a cached layer that scrolled into view.
    int32_t ClipX0 = 0, ClipY0 = 0, ClipX1 = 0x7FFFFFFF, ClipY1 = 0x7FFFFFFF;
    void SetClip(int32_t x0, int32_t y0, int32_t x1, int32_t y1) { ClipX0 = x0; ClipY0 = y0; ClipX1 = x1; ClipY1 = y1; }
    void ResetClip() { ClipX0 = 0; ClipY0 = 0; ClipX1 = 0x7FFFFFFF; ClipY1 = 0x7FFFFFFF; }
    /// Clears colour and depth inside [x0,x1) x [y0,y1).
    void ClearRect(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t rgba) {
        x0 = std::max<int32_t>(0, x0); y0 = std::max<int32_t>(0, y0); x1 = std::min<int32_t>(Width, x1); y1 = std::min<int32_t>(Height, y1);
        for (int32_t y = y0; y < y1; y++) {
            std::fill(Color.begin() + (size_t)y * Width + x0, Color.begin() + (size_t)y * Width + x1, rgba);
            std::fill(Depth.begin() + (size_t)y * Width + x0, Depth.begin() + (size_t)y * Width + x1, std::numeric_limits<float>::infinity());
            if (!Room.empty()) std::fill(Room.begin() + (size_t)y * Width + x0, Room.begin() + (size_t)y * Width + x1, (uint16_t)65535);
        }
    }

    Framebuffer() {}
    Framebuffer(int32_t w, int32_t h) { Resize(w, h); }

    void Resize(int32_t w, int32_t h) {
        if (w == Width && h == Height && !Color.empty()) return;
        Width = w; Height = h;
        Color.assign((size_t)w * h, 0);
        Depth.assign((size_t)w * h, std::numeric_limits<float>::infinity());
        if (!Room.empty()) Room.assign((size_t)w * h, 65535);
    }

    /// Enables/disables the per-pixel room ids (deferred lighting).
    void EnableRoom(bool on) { if (on) Room.assign(Color.size(), 65535); else { Room.clear(); Room.shrink_to_fit(); } }
    void Clear(uint32_t rgba) {
        std::fill(Color.begin(), Color.end(), rgba);
        if (!Room.empty()) std::fill(Room.begin(), Room.end(), (uint16_t)65535);
        std::fill(Depth.begin(), Depth.end(), std::numeric_limits<float>::infinity());
    }

    static uint32_t Pack(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
    }

    /// Convert to RGB565 (e.g. for the 3DS framebuffer); dst must hold Width*Height entries.
    void ToRGB565(uint16_t* dst) const {
        size_t n = Color.size();
        for (size_t i = 0; i < n; i++) {
            uint32_t c = Color[i];
            dst[i] = (uint16_t)(((c & 0xF8) << 8) | ((c >> 5) & 0x7E0) | ((c >> 19) & 0x1F));
        }
    }
};

}}
