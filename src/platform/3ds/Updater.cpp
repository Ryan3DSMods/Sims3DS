/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims — see Updater.h. The check runs on its own thread and touches neither the SD card nor the screens. The CIA is held in
// memory until it is verified, then handed to AM, which installs it over this title; the running copy is in memory.
#include "platform/3ds/Updater.h"
#include <3ds.h>
#include <malloc.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#ifdef SIMS_HAVE_CURL
#include <curl/curl.h>
#endif

#ifndef SIMS_VERSION
#define SIMS_VERSION "dev"
#endif
#ifndef SIMS_UPDATE_URL
#define SIMS_UPDATE_URL "https://ryan3dsmods.github.io/Sims3DS/dist/"
#endif

#ifdef SIMS_OLD3DS // every console its own file (docs/RELEASING.md)
#define SIMS_UPDATE_TXT "update-old3ds.txt"
#define SIMS_UPDATE_CIA "sims-old3ds.cia"
#else
#define SIMS_UPDATE_TXT "update.txt"
#define SIMS_UPDATE_CIA "sims.cia"
#endif

using simapp::update::Info;
using simapp::update::Updater;
typedef std::vector<uint8_t> Bytes;

// AM side: usable without the network part.
static bool InstallCia(const Bytes& file, const Updater::Progress& progress, std::string& error) {
    auto fail = [&](const char* step, Result rc) { char b[64]; snprintf(b, sizeof b, "%s %08lX", step, (unsigned long)rc); error = b; return false; };
    Result rc = amInit();
    if (R_FAILED(rc)) return fail("am", rc);
    aptSetHomeAllowed(false); // not half-way through
    Handle cia = 0;
    bool ok = true;
    rc = AM_StartCiaInstall(MEDIATYPE_SD, &cia);
    if (R_FAILED(rc)) ok = fail("start", rc);
    const u32 CHUNK = 128 * 1024;
    for (size_t off = 0; ok && off < file.size();) {
        u32 n = (u32)std::min<size_t>(CHUNK, file.size() - off), done = 0;
        rc = FSFILE_Write(cia, &done, off, file.data() + off, n, FS_WRITE_FLUSH);
        if (R_FAILED(rc) || done != n) { ok = fail("write", rc); break; }
        off += n;
        progress((float)off / (float)file.size());
    }
    if (ok) {
        rc = AM_FinishCiaInstall(cia);
        if (R_FAILED(rc)) ok = fail("finish", rc);
    } else if (cia) AM_CancelCIAInstall(cia); // the installed version stays
    aptSetHomeAllowed(true);
    amExit();
    return ok;
}

#ifdef SIMS_HAVE_CURL
static u32* g_Soc = nullptr;
static void NetClose();
static bool NetOpen() {
    if (g_Soc) return true;
    g_Soc = (u32*)memalign(0x1000, 0x100000);
    if (g_Soc == nullptr) return false;
    if (R_FAILED(socInit(g_Soc, 0x100000))) { free(g_Soc); g_Soc = nullptr; return false; }
    // devkitPro's mbedTLS takes its keys from sslcGenerateRandomData and does not look at the result: without a working
    // source the connection would not be secret, so then there is no connection.
    u8 test[16];
    if (R_FAILED(sslcInit(0))) { printf("update: no random numbers\n"); socExit(); free(g_Soc); g_Soc = nullptr; return false; }
    if (R_FAILED(sslcGenerateRandomData(test, sizeof test))) { printf("update: no random numbers\n"); NetClose(); return false; }
    return true;
}
static void NetClose() {
    if (g_Soc == nullptr) return;
    sslcExit(); socExit(); free(g_Soc); g_Soc = nullptr;
}

// Encryption needs more stack than the main thread has: transfers run on a thread of their own.
struct Transfer { Bytes* Out; size_t Limit; volatile bool Cancel; volatile u32 Now; std::string Error; };
static size_t OnData(char* p, size_t s, size_t n, void* u) {
    auto t = (Transfer*)u;
    if (t->Out->size() + s * n > t->Limit) return 0; // more than announced: stop
    t->Out->insert(t->Out->end(), (uint8_t*)p, (uint8_t*)p + s * n);
    return s * n;
}
static int OnProgress(void* u, curl_off_t, curl_off_t now, curl_off_t, curl_off_t) {
    auto t = (Transfer*)u;
    t->Now = (u32)now;
    return t->Cancel ? 1 : 0;
}

extern const char g_UpdateRoots[]; // UpdaterRoots.cpp: the certificate authorities accepted (PEM)
static bool Fetch(const std::string& url, Transfer& t, long seconds) {
    CURL* c = curl_easy_init();
    if (!c) return false;
    t.Out->clear();
    t.Out->reserve(t.Limit);
    curl_blob ca = { (void*)g_UpdateRoots, strlen(g_UpdateRoots), CURL_BLOB_NOCOPY };
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &ca);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 4L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
    if (seconds) curl_easy_setopt(c, CURLOPT_TIMEOUT, seconds);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 200L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "Sims3DS/" SIMS_VERSION);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, OnData);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &t);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, OnProgress);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, &t);
    CURLcode rc = curl_easy_perform(c);
    curl_easy_cleanup(c);
    if (rc != CURLE_OK) t.Error = curl_easy_strerror(rc);
    return rc == CURLE_OK;
}

class NetUpdater : public Updater {
public:
    std::string CurrentVersion() override { return SIMS_VERSION; }
    ~NetUpdater() override { Join(); }
    void StartCheck() override {
        u32 wifi = 0;
        if (R_FAILED(acInit())) { _Done = true; return; }
        Result rc = ACU_GetWifiStatus(&wifi);
        acExit();
        if (R_FAILED(rc) || wifi == 0 || !NetOpen()) { _Done = true; return; } // no Wi-Fi: no waiting
        curl_global_init(CURL_GLOBAL_DEFAULT);
        Start(SIMS_UPDATE_TXT, 4096, 20);
    }
    bool CheckDone(std::string& t) override {
        if (_Taken || !Finished()) return false;
        Join();
        _Taken = true;
        if (_Ok) t.assign(_Data.begin(), _Data.end());
        else t.clear();
        NetClose(); // open only while it is needed
        Report();
        return true;
    }
    bool Download(const Info& info, Bytes& f, const Progress& p) override {
        if (!NetOpen()) return false;
        aptSetHomeAllowed(false);
        Start(SIMS_UPDATE_CIA, info.Size, 0);
        while (!Finished()) {
            hidScanInput();
            if (hidKeysDown() & KEY_B) _T.Cancel = true;
            if (!p((float)_T.Now / (float)info.Size)) _T.Cancel = true;
            svcSleepThread(50 * 1000000LL);
        }
        Join();
        aptSetHomeAllowed(true);
        NetClose();
        Report();
        f.swap(_Data);
        return _Ok;
    }
    bool Install(const Bytes& f, const Progress& p, std::string& e) override { return InstallCia(f, p, e); }
    void RestartOnExit() override { aptSetChainloaderToSelf(); }
    void Stop() { _T.Cancel = true; Join(); }
private:
    Thread _Thread = nullptr;
    bool _Done = false, _Taken = false, _Ok = false;
    long _Seconds = 0;
    std::string _Url;
    Bytes _Data;
    Transfer _T = { nullptr, 0, false, 0, "" };

    void Report() { if (!_Ok && !_T.Error.empty()) printf("update: %s: %s\n", _Url.c_str(), _T.Error.c_str()); fflush(stdout); } // main thread: the log is on the SD card

    bool Finished() { return __atomic_load_n(&_Done, __ATOMIC_ACQUIRE); }
    void Join() { if (_Thread) { threadJoin(_Thread, U64_MAX); threadFree(_Thread); _Thread = nullptr; } }
    void Start(const char* file, size_t limit, long seconds) {
        _Url = std::string(SIMS_UPDATE_URL) + file;
        _T.Out = &_Data; _T.Limit = limit; _T.Cancel = false; _T.Now = 0; _T.Error.clear();
        _Seconds = seconds; _Ok = false; _Done = false;
        s32 prio = 0x30;
        svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
        _Thread = threadCreate([](void* u) {
            auto self = (NetUpdater*)u;
            self->_Ok = Fetch(self->_Url, self->_T, self->_Seconds);
            __atomic_store_n(&self->_Done, true, __ATOMIC_RELEASE);
        }, this, 128 * 1024, prio + 1, -2, false);
        if (_Thread == nullptr) _Done = true;
    }
};
static NetUpdater* g_Updater = nullptr;
Updater* CreateUpdater() {
    if (envIsHomebrew()) return nullptr;
    if (!g_Updater) g_Updater = new NetUpdater();
    return g_Updater;
}
void UpdaterShutdown() { if (g_Updater) g_Updater->Stop(); NetClose(); }
#else
Updater* CreateUpdater() { (void)&InstallCia; return nullptr; }
void UpdaterShutdown() {}
#endif
