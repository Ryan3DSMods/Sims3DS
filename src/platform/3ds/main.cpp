/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims — Nintendo 3DS entry point (thin platform layer).
//
// Everything game-related lives in src/app (shared with the host simulator src/tools/sim3ds_host.cpp); this
// file only does what needs libctru:
//   * New 3DS: 804 MHz + L2 cache (osSetSpeedupEnable), both screens as BGR8 framebuffers;
//   * input: hid buttons / touch / circle pad (+ ZL/ZR/C-stick, ir:rst on the New 3DS) -> simapp::AppInput;
//   * output: the app's 32-bit canvases are rotated into libctru's portrait framebuffers
//     (column-major, x -> column, y flipped: dst[(x * 240 + (239 - y)) * 3] = B,G,R);
//   * time: the ARM11 system tick.
//
// SD card layout: see src/app/README.md (sdmc:/3ds/sims/GameData/..., UserData/...).
#include <3ds.h>
#include <algorithm>
#include <3ds/allocator/mappable.h>
#include <sys/stat.h>
#include <sys/iosupport.h>
#include <type_traits>
#include <cstdio>
#include <cstring>
#include <exception>
#include <malloc.h>
#include <new>
#include <string>
#include "app/App.h"
#include "app/cas/TouchKeyboard.h"
#include "audio/GameAudio.h"
#include "vitaboy/Animation.h"
#include "vitaboy/content/TS1AvatarProvider.h"
#include "core/pool.h"
#include "world/World.h"
#include "platform/3ds/AudioNdsp.h"
#include "files/FilePool.h"
#include "platform/3ds/Updater.h"
#include "platform/3ds/Blit.h"

using namespace simapp;

// TS1(sims): libctru splits the free memory into the app heap (malloc/new) and the linear heap (GPU/DSP-visible),
// giving the linear heap up to 32 MB by default. This app draws in software: linear memory only holds the framebuffers
// (~1.5 MB) and the NDSP wave buffers, so 8 MB is plenty and the game gets ~24 MB more heap (HBL: ~88 -> ~112 MB).
extern "C" { u32 __ctru_linear_heap_size = 8 * 1024 * 1024; }

// FIX(sims): replaces libctru's weak __system_allocateHeaps. With only __ctru_linear_heap_size set, libctru gives the
// app heap ALL remaining memory - but the heap area (OS_HEAP_AREA_BEGIN..END) holds at most 96 MB, so in the CIA's
// 178 MB mode (and large Homebrew Launcher takeovers) svcControlMemory failed and the app stopped in svcBreak before
// main(). Here the app heap is capped to the heap area and the rest goes to the linear heap (max 32 MB, like libctru).
extern "C" {
extern u32 __ctru_heap, __ctru_heap_size, __ctru_linear_heap;
extern char* fake_heap_start;
extern char* fake_heap_end;
void __system_allocateHeaps(void) {
    Handle reslimit = 0;
    if (R_FAILED(svcGetResourceLimit(&reslimit, CUR_PROCESS_HANDLE))) svcBreak(USERBREAK_PANIC);
    s64 maxCommit = 0, currentCommit = 0;
    ResourceLimitType reslimitType = RESLIMIT_COMMIT;
    svcGetResourceLimitLimitValues(&maxCommit, reslimit, &reslimitType, 1);
    svcGetResourceLimitCurrentValues(&currentCommit, reslimit, &reslimitType, 1);
    svcCloseHandle(reslimit);
    u32 remaining = (u32)(maxCommit - currentCommit) & ~0xFFFu;

    const u32 heapAreaMax = (u32)(OS_HEAP_AREA_END - OS_HEAP_AREA_BEGIN); // 96 MB
    const u32 linearCap = 32u << 20;
#ifdef SIMS_OLD3DS
    u32 linear = 3u << 20; // screens and sound use 1.5 MB; every other MB is for the game
#else
    u32 linear = 8u << 20;
#endif
    if (linear > remaining / 2) linear = (remaining / 2) & ~0xFFFu;
    u32 heap = remaining - linear;
    if (heap > heapAreaMax) {
        heap = heapAreaMax;
        linear = remaining - heap;
        if (linear > linearCap) linear = linearCap;
    }
    __ctru_heap_size = heap;
    __ctru_linear_heap_size = linear;

    if (R_FAILED(svcControlMemory(&__ctru_heap, OS_HEAP_AREA_BEGIN, 0x0, __ctru_heap_size, MEMOP_ALLOC,
                                  (MemPerm)(MEMPERM_READ | MEMPERM_WRITE))))
        svcBreak(USERBREAK_PANIC);
    if (R_FAILED(svcControlMemory(&__ctru_linear_heap, 0x0, 0x0, __ctru_linear_heap_size, MEMOP_ALLOC_LINEAR,
                                  (MemPerm)(MEMPERM_READ | MEMPERM_WRITE))))
        svcBreak(USERBREAK_PANIC);
    mappableInit(OS_MAP_AREA_BEGIN, OS_MAP_AREA_END);
    fake_heap_start = (char*)__ctru_heap;
    fake_heap_end = fake_heap_start + __ctru_heap_size;
}
}

// TS1(sims) hardware pass: every file system operation of the main thread on the SD card, counted and timed (system
// ticks around the FS service call) into FSO::Files::Fs for the step / heartbeat lines of log.txt (src/app/README.md
// "Calibrated SD cost model"). libctru's sdmc device table lives in writable memory: its entries are wrapped in place.
// Each wrapper forwards whatever the device function takes (signature-agnostic templates), so it builds with any
// newlib devoptab layout.
namespace sdhook {
static devoptab_t g_Orig;
static int g_OpenFiles = 0; // FIX(sims) HOME: files open on the SD card right now, all threads (log.txt)
enum Kind { kOpen, kClose, kRead, kWrite, kSeek, kStat, kDirOpen, kDirNext, kOther };
static void Account(int kind, double ms, long long bytes) {
    auto& f = FSO::Files::Fs;
    switch (kind) {
        case kOpen: f.Opens++; f.OpenMs += ms; break;
        case kClose: f.Closes++; f.CloseMs += ms; break;
        case kRead: f.Reads++; f.ReadMs += ms; if (bytes > 0) f.BytesRead += (uint64_t)bytes; break;
        case kWrite: f.Writes++; f.WriteMs += ms; if (bytes > 0) f.BytesWritten += (uint64_t)bytes; break;
        case kSeek: f.Seeks++; f.SeekMs += ms; break;
        case kStat: f.Stats++; f.StatMs += ms; break;
        case kDirOpen: f.DirOpens++; f.DirMs += ms; break;
        case kDirNext: f.DirReads++; f.DirMs += ms; break;
        default: break;
    }
}
static bool g_InHook = false;
template <typename T, T devoptab_t::*Field, int K> struct Hook;
template <typename R, typename... A, R (*devoptab_t::*Field)(A...), int K> struct Hook<R (*)(A...), Field, K> {
    static R Track(R r) {
        if constexpr (K == kOpen) { if (r >= 0) __atomic_add_fetch(&g_OpenFiles, 1, __ATOMIC_RELAXED); }
        if constexpr (K == kClose) __atomic_sub_fetch(&g_OpenFiles, 1, __ATOMIC_RELAXED);
        return r;
    }
    static R Call(A... a) {
        // other threads (the music stream) and the log writes made by the heartbeat itself are not counted
        if (threadGetCurrent() != nullptr || g_InHook) return Track((g_Orig.*Field)(a...));
        u64 t0 = svcGetSystemTick();
        R r = Track((g_Orig.*Field)(a...));
        double ms = (double)(svcGetSystemTick() - t0) / (double)(SYSCLOCK_ARM11 / 1000);
        long long bytes = 0;
        if constexpr (std::is_integral<R>::value) bytes = (long long)r;
        Account(K, ms, bytes);
        // the heartbeat only after reads / opens / stats / directory reads: a write or close can be stdout's own flush
        // (printing from inside it would re-enter that stream)
        if (FSO::Files::FsOps::OnOp && (K == kOpen || K == kRead || K == kStat || K == kDirOpen || K == kDirNext)) {
            g_InHook = true; FSO::Files::FsOps::OnOp(); g_InHook = false;
        }
        return r;
    }
};
#define SIMS_HOOK(field, kind) if (dev->field) dev->field = &Hook<decltype(devoptab_t::field), &devoptab_t::field, kind>::Call
static decltype(devoptab_t::open_r) g_Hooked = nullptr; // our open_r, once installed
static void Install() {
    devoptab_t* dev = const_cast<devoptab_t*>(GetDeviceOpTab("sdmc"));
    if (dev == nullptr || dev->open_r == g_Hooked) return; // (a remounted card keeps its wrapped table)
    g_Orig = *dev;
    SIMS_HOOK(open_r, kOpen);
    SIMS_HOOK(close_r, kClose);
    SIMS_HOOK(read_r, kRead);
    SIMS_HOOK(write_r, kWrite);
    SIMS_HOOK(seek_r, kSeek);
    SIMS_HOOK(stat_r, kStat);
    SIMS_HOOK(diropen_r, kDirOpen);
    SIMS_HOOK(dirnext_r, kDirNext);
    g_Hooked = dev->open_r;
}
#undef SIMS_HOOK
} // namespace sdhook

static const char* DATA_ROOT = "sdmc:/3ds/sims";
static const char* CACHE_DIR = "sdmc:/3ds/sims/cache";

static double NowMs() {
    return (double)svcGetSystemTick() / (double)(SYSCLOCK_ARM11 / 1000);
}

static void BlitCanvas(const Canvas& c, gfxScreen_t screen) {
    u16 fbW = 0, fbH = 0; // fbW = 240 (screen height), fbH = 400/320 (screen width)
    u8* fb = gfxGetFramebuffer(screen, GFX_LEFT, &fbW, &fbH);
    if (fb == nullptr || c.Width != fbH || c.Height != fbW) return;
    BlitRotated(c.Px.data(), c.Width, c.Height, fb);
    GSPGPU_FlushDataCache(fb, (u32)fbW * fbH * 3);
    gfxScreenSwapBuffers(screen, false);
}

// Frames that took longer than a refresh (~16.7 ms) do not wait for VBlank again: the swap queued by
// gfxSwapBuffers has long taken effect by the time the next frame is written, and waiting would quantize a
// 35 ms frame to 50 ms (20 fps) instead of ~28 fps.
static double g_lastPresent = 0;
static void PresentFrame(App& app) {
    BlitCanvas(app.Top, GFX_TOP);
    if (app.BottomDrawn) BlitCanvas(app.Bottom, GFX_BOTTOM);
    double now = NowMs();
    if (now - g_lastPresent < 15.0) gspWaitForVBlank();
    g_lastPresent = NowMs();
}

// FIX(sims) HOME: pressing HOME made the HOME Menu itself stop with an error (svcBreak in the menu process) on hardware, in
// both memory modes, with a flat banner and with the sound device shut down. When it comes up the HOME Menu opens its
// own files on the same SD card, and it aborts when that fails; the game kept up to 16 archives, the music file and the
// SD archive open all that time. So the game now gives back everything on the card before it hands over the screens, and
// takes it back on return. APT hooks run inside aptMainLoop() / aptExit() on the main thread, never in a save or a load.
#ifdef SIMS_OLD3DS
// ADDED(sims): the game's own keyboard (see TouchKeyboard.h); returns when the player is done, as the system's does.
static bool RunTouchKeyboard(const cas::CASTextRequest& req, std::string& result) {
    printf("keyboard: open\n"); fflush(stdout);
    cas::TouchKeyboard kb(req);
    Canvas c;
    c.Resize(320, 240);
    AppInput in;
    bool was = true; // the touch that opened it does not count
    double last = NowMs();
    auto r = cas::TouchKeyboard::Result::Open;
    while (r == cas::TouchKeyboard::Result::Open && aptMainLoop()) {
        hidScanInput();
        u32 d = hidKeysDown(), h = hidKeysHeld();
        in.Down = ((d & KEY_START) ? BTN_START : 0) | ((d & KEY_SELECT) ? BTN_SELECT : 0) | ((d & KEY_B) ? BTN_B : 0) |
                  ((d & KEY_L) ? BTN_L : 0) | ((d & KEY_R) ? BTN_R : 0);
        in.Touching = (h & KEY_TOUCH) != 0;
        if (in.Touching) { touchPosition tp; hidTouchRead(&tp); in.TouchX = tp.px; in.TouchY = tp.py; }
        in.TouchDown = in.Touching && !was;
        in.TouchUp = !in.Touching && was;
        was = in.Touching;
        double now = NowMs();
        r = kb.Update(in, now - last);
        last = now;
        if (kb.Changed) { kb.Draw(c); }
        BlitCanvas(c, GFX_BOTTOM);
        gspWaitForVBlank();
    }
    hidScanInput();
    printf("keyboard: closed\n"); fflush(stdout);
    if (r != cas::TouchKeyboard::Result::Ok) return false;
    result = kb.Text;
    return true;
}
#endif

static const char* LOG_PATH = "sdmc:/3ds/sims/log.txt";
static bool g_LogOpen = false;   // stdout goes to log.txt (the "debug" file exists)
static bool g_SdReleased = false;
static App* g_App = nullptr;
static void ReleaseSdCard() {
    if (g_SdReleased) return;
    if (g_App) g_App->ReleaseFiles();
    FSO::Files::FilePool::CloseAll();
    if (g_LogOpen) { // the log itself is the one file left
        printf("HOME: %d file(s) open besides the log, giving back the SD card\n", sdhook::g_OpenFiles - 1);
        fclose(stdout);
    }
    archiveUnmount("sdmc");
    g_SdReleased = true;
}
static void ReacquireSdCard() {
    if (!g_SdReleased) return;
    Result rc = -1;
    for (int i = 0; i < 100; i++) { // the card can be busy for a moment while the HOME Menu finishes writing
        rc = archiveMountSdmc();
        if (R_SUCCEEDED(rc) && GetDeviceOpTab("sdmc") != nullptr) break;
        svcSleepThread(20000000LL);
    }
    sdhook::Install();
    g_SdReleased = false;
    if (g_LogOpen) {
        if (freopen(LOG_PATH, "a", stdout) == nullptr) g_LogOpen = false;
        else { printf("HOME: back in the game, SD card %s (%08lX)\n", R_SUCCEEDED(rc) ? "open" : "FAILED", (unsigned long)rc); fflush(stdout); }
    }
}

static aptHookCookie g_aptCookie;
static void OnAptEvent(APT_HookType hook, void*) {
    switch (hook) {
    case APTHOOK_ONSUSPEND: // the HOME Menu takes over
        // the last swap must be on screen: libctru now tells the HOME Menu where our picture is
        gspWaitForVBlank(); gspWaitForVBlank();
        simaudio::GameAudio::Get().SetSuspended(true); // also closes the music file
        ReleaseSdCard();
        break;
    case APTHOOK_ONRESTORE:
        ReacquireSdCard();
        simaudio::GameAudio::Get().SetSuspended(false);
        break;
    case APTHOOK_ONSLEEP: // lid closed: nobody else needs the card
        simaudio::GameAudio::Get().SetSuspended(true); fflush(stdout); break;
    case APTHOOK_ONWAKEUP:
        simaudio::GameAudio::Get().SetSuspended(false); break;
    // FIX(sims) SAVE: closed from the HOME menu / power button. Every save is a blocking call on this thread
    // (files/SafeFile.h: .new written, flushed, closed, then renamed), so no save is ever half-done here.
    case APTHOOK_ONEXIT:
        FSO::Files::FilePool::CloseAll(); fflush(stdout); break;
    default: break;
    }
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    // ADDED(sims): SIMS_OLD3DS = the version for the regular 3DS / 3DS XL / 2DS (`make OLD3DS=1`): 268 MHz, no L2 cache, 80 MB.
    // On a New 3DS it leaves the extra speed off, so it runs there as it would on a regular one.
#ifdef SIMS_OLD3DS
    const bool old3dsBuild = true;
#else
    const bool old3dsBuild = false;
#endif
    osSetSpeedupEnable(!old3dsBuild); // New 3DS: 804 MHz + L2 cache (no effect on the old 3DS)
    gfxInit(GSP_BGR8_OES, GSP_BGR8_OES, false);
    gfxSet3D(false);
    bool isNew3DS = false;
    APT_CheckNew3DS(&isNew3DS);
    const bool lite = old3dsBuild || !isNew3DS;
    if (!isNew3DS && !old3dsBuild && !envIsHomebrew()) { // 64 MB is not enough here: say which version is
        consoleInit(GFX_TOP, nullptr);
        printf("\x1b[8;6HThis is the version for the New 3DS.\x1b[11;4HYour console needs the version for the\x1b[12;4Hregular 3DS / 3DS XL / 2DS:"
               "\x1b[14;4Hryan3dsmods.github.io/Sims3DS\x1b[18;4HYour game files and saves stay as they\x1b[19;4Hare.\x1b[24;4HSTART: close");
        while (aptMainLoop()) { hidScanInput(); if (hidKeysDown() & KEY_START) break; gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank(); }
        gfxExit();
        return 0;
    }
    aptHook(&g_aptCookie, OnAptEvent, nullptr);
    // New 3DS ZL/ZR/C-stick: libctru's hidInit starts ir:rst itself and merges ZL/ZR into hidKeysHeld()

    sdhook::Install(); // TS1(sims) hardware pass: SD operations counted + timed for log.txt
    mkdir(DATA_ROOT, 0777);
    mkdir(CACHE_DIR, 0777);
    // optional log: create an empty file "debug" next to the data to get stdout in log.txt
    bool logSteps = false;
    if (FILE* dbg = fopen("sdmc:/3ds/sims/debug", "r")) {
        fclose(dbg);
        g_LogOpen = freopen(LOG_PATH, "w", stdout) != nullptr;
        logSteps = true;
        printf("sims: %s 3DS%s, application memory %.1f MB (not mapped %.1f MB), app heap %.1f MB, linear heap %.1f MB (free %.1f MB)\n",
               isNew3DS ? "New" : "Old", lite ? " (lite)" : "", osGetMemRegionSize(MEMREGION_APPLICATION) / 1048576.0,
               osGetMemRegionFree(MEMREGION_APPLICATION) / 1048576.0, __ctru_heap_size / 1048576.0,
               __ctru_linear_heap_size / 1048576.0, linearSpaceFree() / 1048576.0);
        fflush(stdout);
    }

    // sound: SoundData/, Music/ and the pack folders next to GameData (src/audio/README.md); silent without them
    st::pool::Init(lite ? 10u << 20 : 20u << 20); // FIX(sims) memory: pictures, sounds, clothes, animations (core/pool.h)
    {
        simaudio::GameAudio::Config acfg;
        acfg.DataRoot = DATA_ROOT;
        if (lite) acfg.SampleCacheBytes = 2u << 20; // FIX(sims) memory
        acfg.OutputRate = lite ? 16364 : 32728; // the regular 3DS mixes on the core it shares with the system
        if (simaudio::GameAudio::Get().Init(acfg))
            simaudio::GameAudio::Get().SetBackend(std::unique_ptr<simaudio::AudioBackend>(new simaudio::NdspBackend()));
    }

#ifdef SIMS_OLD3DS
    cas::TouchKeyboardLoop = RunTouchKeyboard;
#endif
    App* app = new App();
    App::Config cfg;
    cfg.DataRoot = DATA_ROOT;
    cfg.CacheDir = CACHE_DIR;
    if (R_SUCCEEDED(cfguInit())) { // FIX(sims) #2
        u8 lang = 0;
        if (R_SUCCEEDED(CFGU_GetSystemLanguage(&lang))) cfg.SystemLanguage = lang;
        cfguExit();
    }
    cfg.ScrollBuffer = 64;      // 3 static layers x 464x304 x 8 bytes = 3.4 MB
    cfg.VMBudgetMs = 14.0;      // at most ~14 ms of SimAntics per frame; ultra speed degrades gracefully
    if (lite) { cfg.VMBudgetMs = 25.0; cfg.VMBudgetFast = 1.8; cfg.BottomInterval = 4; FSO::Vitaboy::Animation::KeyframeBudgetBytes = 1536u << 10; FSO::Content::TS1::TS1BCFProvider::PackedBudgetBytes = 768u << 10; FSO::LotView::World::SlackRows = 24; } // slower frames: more simulation per frame, fewer touch screens
    cfg.ThumbInterval = lite ? 1 : 2;      // touch-screen copy of the lot at half rate (saves ~1.5 M instructions/frame)
    cfg.NowMs = NowMs;
    cfg.Updates = CreateUpdater(); // ADDED(sims): "There is a new version"
    // TS1(sims): one timestamped line per loading step in log.txt with the memory left (App::InstallLoadHooks)
    cfg.LogSteps = logSteps;
    // FIX(sims) hardware pass: "app free" was osGetMemRegionFree(APPLICATION), which never changes after start-up
    // (__system_allocateHeaps commits the whole app heap before main: 46.3 MB on every line of the first log was the
    // part of the 178 MB that is in neither heap). Now: what malloc can still hand out = the heap's size minus what
    // the arena took from it, plus the free blocks inside the arena.
    cfg.HeapFree = []() -> size_t { // FIX(sims) memory: App::GuardMemory
        struct mallinfo mi = mallinfo();
        return (size_t)__ctru_heap_size - (size_t)mi.arena + (size_t)mi.fordblks;
    };
    cfg.MemInfo = []() {
        struct mallinfo mi = mallinfo();
        double heapFree = ((double)__ctru_heap_size - (double)mi.arena + (double)mi.fordblks) / 1048576.0;
        char buf[192];
        snprintf(buf, sizeof buf, "heap used %.1f MB (arena %.1f MB of %.1f), heap free %.1f MB, linear free %.1f MB",
                 mi.uordblks / 1048576.0, mi.arena / 1048576.0, __ctru_heap_size / 1048576.0, heapFree, linearSpaceFree() / 1048576.0);
        return std::string(buf);
    };
    app->Present = [app]() { PresentFrame(*app); };
    try {
        app->Init(cfg);
    } catch (std::bad_alloc&) {
        printf("init: out of memory\n");
        fflush(stdout);
    } catch (std::exception& e) {
        printf("init: %s\n", e.what());
        fflush(stdout);
    }

    g_App = app;
    AppInput in;
    double last = NowMs();
    bool wasTouching = false;
    while (aptMainLoop() && !app->QuitRequested) {
        hidScanInput(); // also scans ir:rst on the New 3DS
        u32 down = hidKeysDown();
        u32 held = hidKeysHeld();
        auto map = [](u32 k) {
            uint32_t r = 0;
            if (k & KEY_A) r |= BTN_A;
            if (k & KEY_B) r |= BTN_B;
            if (k & KEY_X) r |= BTN_X;
            if (k & KEY_Y) r |= BTN_Y;
            if (k & KEY_L) r |= BTN_L;
            if (k & KEY_R) r |= BTN_R;
            if (k & KEY_ZL) r |= BTN_ZL;
            if (k & KEY_ZR) r |= BTN_ZR;
            if (k & KEY_START) r |= BTN_START;
            if (k & KEY_SELECT) r |= BTN_SELECT;
            if (k & KEY_DUP) r |= BTN_UP;      // d-pad only (KEY_UP also includes the circle pad)
            if (k & KEY_DDOWN) r |= BTN_DOWN;
            if (k & KEY_DLEFT) r |= BTN_LEFT;
            if (k & KEY_DRIGHT) r |= BTN_RIGHT;
            return r;
        };
        in.Down = map(down);
        in.Held = map(held);
        circlePosition cp;
        hidCircleRead(&cp);
        in.CircleX = cp.dx / 156.0f;
        in.CircleY = cp.dy / 156.0f;
        in.CStickX = in.CStickY = 0;
        if (isNew3DS) {
            circlePosition cs;
            hidCstickRead(&cs);
            in.CStickX = cs.dx / 156.0f;
            in.CStickY = cs.dy / 156.0f;
        }
        bool touching = (held & KEY_TOUCH) != 0;
        if (touching) {
            touchPosition tp;
            hidTouchRead(&tp);
            in.TouchX = tp.px;
            in.TouchY = tp.py;
        }
        in.Touching = touching;
        in.TouchDown = touching && !wasTouching;
        in.TouchUp = !touching && wasTouching; // TouchX/Y keep the last position
        wasTouching = touching;

        double now = NowMs();
        double dt = now - last;
        last = now;
        if (dt > 250) dt = 250; // after a suspend (HOME menu / sleep)
        double f0 = NowMs();
        try {
            app->Frame(in, dt);
        } catch (std::bad_alloc&) {
            static double told = -1e9; // FIX(sims) memory: free what can be freed and go on; one line in 5 seconds
            if (f0 - told > 5000) { told = f0; printf("frame: out of memory | %s\n", cfg.MemInfo().c_str()); fflush(stdout); }
            try { app->OutOfMemory(); } catch (std::exception&) {}
        } catch (std::exception& e) {
            printf("frame: %s\n", e.what());
            fflush(stdout);
        }
        double f1 = NowMs();
        PresentFrame(*app);
        if (logSteps) { // ADDED(sims): the speed of the last 5 seconds of play
            static double t0 = f0, vm = 0, world = 0, ui = 0, work = 0, show = 0, worst = 0; static int n = 0;
            double f2 = NowMs();
            if (dt >= 250) { t0 = f2; vm = world = ui = work = show = worst = 0; n = 0; } // a load or the HOME Menu in between
            else {
                n++; vm += app->Stats.Vm; world += app->Stats.World; ui += app->Stats.Ui; work += f1 - f0; show += f2 - f1; worst = std::max(worst, f2 - f0);
                if (f2 - t0 >= 5000) {
                    printf("speed: %.1f frames/s | a frame %.1f ms: sims %.1f, world %.1f, screens %.1f, other %.1f, show %.1f | slowest %.1f | free %.1f MB + pictures %.1f\n",
                           n * 1000.0 / (f2 - t0), (work + show) / n, vm / n, world / n, ui / n, (work - vm - world - ui) / n, show / n, worst, cfg.HeapFree() / 1048576.0, st::pool::FreeBytes() / 1048576.0);
                    fflush(stdout);
                    t0 = NowMs(); vm = world = ui = work = show = worst = 0; n = 0;
                }
            }
        }
    }
    ReacquireSdCard(); // FIX(sims) HOME: closed from the HOME Menu (no ONRESTORE then)
    g_App = nullptr;
    delete app;
    UpdaterShutdown();
    simaudio::GameAudio::Get().Shutdown();
    gfxExit();
    return 0;
}
