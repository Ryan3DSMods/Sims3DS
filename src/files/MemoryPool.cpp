// sims — see core/pool.h. Pieces lie one after the other, each with a 16-byte head that knows its own and the previous size;
// free ones are also in one of 64 lists by size (4 per power of two) and join their free neighbours at once.
#include "core/pool.h"
#include <cstdint>
#include <cstdlib>
#ifdef __3DS__
#include <3ds.h>
#else
#include <mutex>
#endif

namespace st { namespace pool {

struct Head { uint32_t Size, Prev, Free, Pad; };       // sizes include the head, multiples of 16
struct Links { Head* Next; Head* Back; };
static uint8_t* g_Base = nullptr;
static uint8_t* g_End = nullptr;
static Head* g_List[64];
static uint64_t g_Mask = 0;
static size_t g_Free = 0;
#ifdef __3DS__
static LightLock g_Lock = 1; // = unlocked (LightLock_Init); the sound thread frees sounds too
struct Guard { Guard() { LightLock_Lock(&g_Lock); } ~Guard() { LightLock_Unlock(&g_Lock); } };
#else
static std::mutex g_Lock;
struct Guard { std::lock_guard<std::mutex> G{ g_Lock }; };
#endif

static Links* L(Head* h) { return (Links*)(h + 1); }
static Head* After(Head* h) { return (Head*)((uint8_t*)h + h->Size); }
static int Bin(uint32_t size) { // the list whose pieces are at least as large as its limit, limit <= size
    int log = 31 - __builtin_clz(size);
    int b = (log - 5) * 4 + (int)((size >> (log - 2)) & 3);
    return b < 0 ? 0 : b > 63 ? 63 : b;
}
static void Link(Head* h) {
    int b = Bin(h->Size);
    h->Free = 1;
    L(h)->Back = nullptr;
    L(h)->Next = g_List[b];
    if (g_List[b]) L(g_List[b])->Back = h;
    g_List[b] = h;
    g_Mask |= 1ull << b;
    g_Free += h->Size;
}
static void Unlink(Head* h) {
    int b = Bin(h->Size);
    if (L(h)->Back) L(L(h)->Back)->Next = L(h)->Next; else g_List[b] = L(h)->Next;
    if (L(h)->Next) L(L(h)->Next)->Back = L(h)->Back;
    if (g_List[b] == nullptr) g_Mask &= ~(1ull << b);
    h->Free = 0;
    g_Free -= h->Size;
}
static void SetSize(Head* h, uint32_t size) {
    h->Size = size;
    if ((uint8_t*)After(h) < g_End) After(h)->Prev = size;
}

bool Init(size_t bytes) {
    if (g_Base) return true;
    if (bytes < 4096) return false;
    bytes &= ~(size_t)15;
    uint8_t* raw = (uint8_t*)std::malloc(bytes + 16);
    if (raw == nullptr) return false;
    g_Base = (uint8_t*)(((uintptr_t)raw + 15) & ~(uintptr_t)15);
    g_End = g_Base + bytes;
    Head* h = (Head*)g_Base;
    h->Prev = 0; h->Pad = 0;
    SetSize(h, (uint32_t)bytes);
    Link(h);
    return true;
}
bool Active() { return g_Base != nullptr; }
size_t Size() { return (size_t)(g_End - g_Base); }
size_t FreeBytes() { return g_Free; }

void* Alloc(size_t bytes) {
    if (g_Base != nullptr && bytes < Size()) {
        Guard g;
        uint32_t size = (uint32_t)((bytes + sizeof(Head) + 15) & ~(size_t)15);
        if (size < 32) size = 32;
        Head* h = nullptr;
        // its own list may hold pieces that are a little too small; every piece of a higher list fits
        int b = Bin(size), tries = 0;
        for (Head* p = g_List[b]; p != nullptr && tries < 16; p = L(p)->Next, tries++) if (p->Size >= size && (h == nullptr || p->Size < h->Size)) h = p;
        if (h == nullptr && b < 63) {
            uint64_t m = g_Mask & ~((2ull << b) - 1);
            if (m) h = g_List[__builtin_ctzll(m)];
        }
        if (h == nullptr) for (Head* p = g_List[b]; p != nullptr; p = L(p)->Next) if (p->Size >= size) { h = p; break; }
        if (h != nullptr) {
            Unlink(h);
            if (h->Size >= size + 64) {
                uint32_t rest = h->Size - size;
                SetSize(h, size);
                Head* r = After(h);
                r->Prev = size; r->Pad = 0;
                SetSize(r, rest);
                Link(r);
            }
            return h + 1;
        }
    }
    return std::malloc(bytes ? bytes : 1);
}

void Free(void* p) {
    if (p == nullptr) return;
    if (g_Base == nullptr || (uint8_t*)p < g_Base || (uint8_t*)p >= g_End) { std::free(p); return; }
    Guard g;
    Head* h = (Head*)p - 1;
    Head* n = After(h);
    if ((uint8_t*)n < g_End && n->Free) { Unlink(n); SetSize(h, h->Size + n->Size); }
    if (h->Prev) {
        Head* b = (Head*)((uint8_t*)h - h->Prev);
        if (b->Free) { Unlink(b); SetSize(b, b->Size + h->Size); h = b; }
    }
    Link(h);
}

size_t Largest() {
    if (!g_Mask) return 0;
    Guard g;
    uint32_t most = 0;
    for (Head* p = g_List[63 - __builtin_clzll(g_Mask)]; p != nullptr; p = L(p)->Next) if (p->Size > most) most = p->Size;
    return most - sizeof(Head);
}

bool Check() {
    if (!g_Base) return true;
    Guard g;
    size_t free = 0; uint32_t prev = 0; bool wasFree = false; size_t pieces = 0;
    for (Head* h = (Head*)g_Base; (uint8_t*)h < g_End; h = After(h)) {
        if (h->Size < 32 || (h->Size & 15) || h->Prev != prev || (wasFree && h->Free)) return false;
        wasFree = h->Free != 0;
        if (wasFree) { free += h->Size; pieces++; }
        prev = h->Size;
    }
    for (int b = 0; b < 64; b++) for (Head* p = g_List[b]; p != nullptr; p = L(p)->Next) { if (!p->Free || Bin(p->Size) != b) return false; pieces--; }
    return free == g_Free && pieces == 0;
}
}}
