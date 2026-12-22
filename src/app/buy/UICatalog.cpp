/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims app — see UICatalog.h (FreeSims UI/Controls/Catalog/UICatalog.cs + FreeSO TS1ObjectProvider catalogue)
#include "files/SafeFile.h" // FIX(sims) SAVE
#include "app/buy/UICatalog.h"
#include "app/Font.h"
#include "app/ui/UIGraphics.h"
#include "content/ContentManager.h"
#include "content/TS1NeighbourProvider.h"
#include "content/WorldWallProvider.h"
#include "content/WorldFloorProvider.h"
#include "content/model/WallFloor.h"
#include "files/FAR1/FAR1Archive.h"
#include "files/FilePool.h"
#include "files/formats/iff/IffFile.h"
#include "files/formats/iff/chunks/BMP.h"
#include "files/formats/iff/chunks/CTSS.h"
#include "files/formats/iff/chunks/DGRP.h"
#include "files/formats/iff/chunks/OBJD.h"
#include "files/formats/iff/chunks/SPR.h"
#include "files/formats/iff/chunks/SPR2.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>

namespace simapp {

using FSO::Content::Content;

// UI order -> OBJD bit (see the header)
const uint16_t UICatalog::FunctionBits[8] = { 0x01, 0x02, 0x20, 0x08, 0x04, 0x10, 0x80, 0x40 };
const uint16_t UICatalog::RoomBits[8] = { 0x08, 0x20, 0x02, 0x80, 0x01, 0x04, 0x10, 0x40 };

UICatalog& UICatalog::Get() {
    static UICatalog instance;
    return instance;
}


// TS1(sims): the catalogue scan only needs the OBJD chunks: read them through the file's resource map
// (IffFile::ReadFromFile "OBJD", ~20 KB per file instead of the whole file: ~680 MB with every expansion pack) and
// lay them out as a minimal IFF image (64-byte header + OBJD chunks) for ScanIff.
static bool ElementFile(const UICatalogElement& e, std::string& path, int64_t& base, int64_t& len) {
    auto content = Content::Get();
    if (content == nullptr) return false;
    auto objs = content->WorldObjects.get();
    base = 0;
    if (e.FarIndex >= 0 && e.FarIndex < (int)objs->Archives.size()) {
        auto& arch = objs->Archives[(size_t)e.FarIndex];
        auto it = arch.EntriesByName.find(FSO::Content::ToLowerInvariant(e.File));
        if (it == arch.EntriesByName.end()) return false;
        path = arch.Path; base = it->second.DataOffset; len = it->second.DataLength;
        return true;
    }
    path = e.File;
    len = FSO::Files::FilePool::Size(path);
    return len >= 0;
}

static bool ReadObjdChunks(const UICatalogElement& e, std::vector<uint8_t>& out) {
    std::string path;
    int64_t base = 0, len = 0;
    if (!ElementFile(e, path, base, len)) return false;
    FSO::Files::Formats::IFF::IffFile iff;
    try { iff.ReadFromFile(path, base, (uint32_t)len, true, "OBJD"); } catch (...) { return false; }
    out.assign(64, 0);
    for (auto* c : iff.SilentListAll()) {
        if (c->ChunkType != "OBJD" || c->ChunkProcessed) continue;
        uint32_t size = (uint32_t)c->ChunkData.size() + 76;
        uint8_t h[76] = { 'O', 'B', 'J', 'D', (uint8_t)(size >> 24), (uint8_t)(size >> 16), (uint8_t)(size >> 8), (uint8_t)size,
                          (uint8_t)(c->ChunkID >> 8), (uint8_t)c->ChunkID, (uint8_t)(c->ChunkFlags >> 8), (uint8_t)c->ChunkFlags };
        memcpy(h + 12, c->ChunkLabel.data(), std::min<size_t>(64, c->ChunkLabel.size()));
        out.insert(out.end(), h, h + 76);
        out.insert(out.end(), c->ChunkData.begin(), c->ChunkData.end());
    }
    return out.size() > 64;
}

static inline uint32_t BE32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static inline uint16_t BE16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }

// TS1(sims): raw IFF walk (header 64 bytes, chunk header type/size/id/flags/label = 76 bytes) so the scan
// does not build an IffFile per object.
static void ScanIff(const std::vector<uint8_t>& d, int32_t farIndex, const std::string& file, std::vector<UICatalogElement>& out,
                    const std::set<uint32_t>& known, std::set<uint32_t>& seen) {
    size_t p = 64;
    while (p + 76 <= d.size()) {
        uint32_t size = BE32(&d[p + 4]);
        if (size < 76 || p + size > d.size()) break;
        if (memcmp(&d[p], "OBJD", 4) == 0) {
            const uint8_t* b = &d[p + 76];
            size_t blen = size - 76;
            if (blen >= 4 + 2 * 68) {
                size_t n = (blen - 4) / 2;
                auto f = [&](size_t i) -> uint16_t { return i < n ? (uint16_t)(b[4 + 2 * i] | (b[5 + 2 * i] << 8)) : (uint16_t)0; };
                uint32_t guid = (uint32_t)f(12) | ((uint32_t)f(13) << 16);
                uint16_t numGraphics = f(2), masterID = f(8), disabled = f(14), price = f(16);
                int16_t subIndex = (int16_t)f(9);
                uint16_t room = f(37), func = f(38), ctss = f(39), bmt = f(67);
                bool multiTile = masterID != 0;
                //does this object appear in the catalog? (FreeSO TS1ObjectProvider)
                if ((func > 0 || (bmt > 0 && bmt < 0xFFFF)) && disabled == 0 && (multiTile || numGraphics > 0)
                    && (masterID == 0 || subIndex == -1) && known.count(guid) && !seen.count(guid)) {
                    UICatalogElement e;
                    e.GUID = guid;
                    e.Price = price;
                    char label[65]; memcpy(label, &d[p + 12], 64); label[64] = 0;
                    e.Name = label;
                    e.FunctionFlags = func; e.RoomFlags = room; e.BuildModeType = (bmt == 0xFFFF) ? 0 : bmt;
                    e.Subsort = f(92);
                    { static const size_t town[5] = { 93, 95, 97, 101, 102 }; for (int i = 0; i < 5; i++) e.TownSubsort[i] = f(town[i]); }
                    // FIX(sims) #13: the Makin' Magic and Superstar trash cans remove themselves off community lots (their init
                    // scripts), so they could be seen at home but not bought
                    if (guid == 0xCFD10860 || guid == 0xD45E4BEA) e.Subsort = 0;
                    e.CatalogStringsID = ctss;
                    e.InitialDepreciation = (int16_t)f(33); e.DepreciationLimit = (int16_t)f(36);
                    for (int i = 0; i < 7; i++) e.Ratings[i] = (int16_t)f(80 + (size_t)i);
                    e.SkillFlags = f(87);
                    e.FarIndex = farIndex; e.File = file;
                    out.push_back(e);
                    seen.insert(guid);
                }
            }
        }
        p += size;
    }
}

// FIX(sims) #5: the shipped objects (catalog.cache) and the mods (catalog_mods.cache) are scanned and cached apart, so a
// new mod costs its own files only.
void UICatalog::Scan(bool mods, std::vector<UICatalogElement>& out) {
    out.clear();
    auto content = Content::Get();
    if (content == nullptr) return;
    auto objs = content->WorldObjects.get();
    std::set<uint32_t> known, seen;
    // (far index, file) pairs from the GUID table, in archive order (first archive wins, as in the provider)
    std::set<std::pair<int32_t, std::string>> files;
    for (auto& kv : objs->Entries) {
        auto& r = kv.second;
        if (r.Custom != mods || (!mods && r.FarIndex < 0)) continue; // character files are never sold
        known.insert((uint32_t)kv.first);
        std::string name = r.FarIndex >= 0 ? r.FileName + ".iff" : r.FileName;
        files.insert({ r.FarIndex, name });
    }
    std::vector<uint8_t> bytes;
    for (auto& f : files) {
        UICatalogElement probe; probe.FarIndex = f.first; probe.File = f.second;
        bytes.clear();
        if (!ReadObjdChunks(probe, bytes)) continue; // TS1(sims): OBJD chunks only
        size_t from = out.size();
        ScanIff(bytes, f.first, f.second, out, known, seen);
        // Objects made for the first games (or with old tools) have no sort fields: TS1 lists them under "Other"
        if (mods) for (size_t i = from; i < out.size(); i++) {
            auto& e = out[i];
            bool any = e.Subsort != 0;
            for (auto t : e.TownSubsort) any = any || t != 0;
            if (any || !e.FunctionFlags) continue;
            e.Subsort = SUBSORT_OTHER;
            for (auto& t : e.TownSubsort) t = SUBSORT_OTHER;
        }
    }
}

/// What a cache was made from: the shipped archive objects that no mod replaces, or the mods.
static std::string CacheKey(bool mods) {
    auto objs = Content::Get()->WorldObjects.get();
    if (mods) return "m" + std::to_string(objs->FirstCustomFar) + "-" + objs->CustomSignature;
    size_t n = 0;
    for (auto& kv : objs->Entries) if (!kv.second.Custom && kv.second.FarIndex >= 0) n++;
    return std::to_string(n);
}

static const char* CACHE_MAGIC = "STCAT4";

bool UICatalog::LoadCache(const std::string& path, const std::string& key, std::vector<UICatalogElement>& out) {
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return false;
    char magic[16] = { 0 }, known[64] = { 0 }; unsigned count = 0;
    bool ok = fscanf(fp, "%15s %63s %u\n", magic, known, &count) == 3 && strcmp(magic, CACHE_MAGIC) == 0 && key == known;
    if (ok) {
        char line[1024];
        for (unsigned i = 0; i < count && fgets(line, sizeof line, fp); i++) {
            UICatalogElement e;
            unsigned guid, price, func, room, bmt, sub, town[5], ctss; int far_, idep, dlim;
            int r[7]; unsigned skill;
            char file[512] = { 0 }, name[128] = { 0 };
            // tab separated: the label and file name may contain spaces
            int n = sscanf(line, "%x\t%u\t%x\t%x\t%u\t%x\t%x %x %x %x %x\t%u\t%d\t%d\t%d\t%d %d %d %d %d %d %d\t%x\t%511[^\t]\t%127[^\n]",
                           &guid, &price, &func, &room, &bmt, &sub, &town[0], &town[1], &town[2], &town[3], &town[4], &ctss, &far_, &idep, &dlim,
                           &r[0], &r[1], &r[2], &r[3], &r[4], &r[5], &r[6], &skill, file, name);
            if (n < 24) { ok = false; break; }
            e.GUID = guid; e.Price = price; e.FunctionFlags = (uint16_t)func; e.RoomFlags = (uint16_t)room;
            e.BuildModeType = (uint16_t)bmt; e.Subsort = (uint16_t)sub; for (int k = 0; k < 5; k++) e.TownSubsort[k] = (uint16_t)town[k];
            e.CatalogStringsID = (uint16_t)ctss; e.FarIndex = far_; e.InitialDepreciation = (int16_t)idep;
            e.DepreciationLimit = (int16_t)dlim;
            for (int k = 0; k < 7; k++) e.Ratings[k] = (int16_t)r[k];
            e.SkillFlags = (uint16_t)skill;
            e.File = e.FarIndex < 0 ? Content::Get()->SimsCompleteDir + "/" + file : std::string(file); e.Name = name;
            out.push_back(e);
        }
    }
    fclose(fp);
    if (!ok) out.clear();
    return ok;
}

void UICatalog::SaveCache(const std::string& path, const std::string& key, const std::vector<UICatalogElement>& in) {
    FILE* fp = FSO::Files::SafeFile::BeginWrite(path); // FIX(sims) SAVE: a cut cache must not be read as a short catalogue
    if (!fp) return;
    auto content = Content::Get();
    fprintf(fp, "%s %s %u\n", CACHE_MAGIC, key.c_str(), (unsigned)in.size());
    for (auto& e : in) {
        std::string name = e.Name;
        for (auto& ch : name) if (ch == '\t' || ch == '\n' || ch == '\r') ch = ' ';
        fprintf(fp, "%X\t%u\t%X\t%X\t%u\t%X\t%X %X %X %X %X\t%u\t%d\t%d\t%d\t%d %d %d %d %d %d %d\t%X\t%s\t%s\n",
                e.GUID, e.Price, e.FunctionFlags, e.RoomFlags, e.BuildModeType, e.Subsort, e.TownSubsort[0], e.TownSubsort[1], e.TownSubsort[2], e.TownSubsort[3], e.TownSubsort[4],
                e.CatalogStringsID, e.FarIndex, e.InitialDepreciation, e.DepreciationLimit,
                e.Ratings[0], e.Ratings[1], e.Ratings[2], e.Ratings[3], e.Ratings[4], e.Ratings[5], e.Ratings[6],
                e.SkillFlags, (e.FarIndex < 0 ? content->WorldObjects->RelativeToInstall(e.File) : e.File).c_str(), name.empty() ? "?" : name.c_str());
    }
    FSO::Files::SafeFile::EndWrite(path, fp);
}

void UICatalog::AddSpecials() {
    _Specials.clear();
    auto content = Content::Get();
    // AddWallpapers (C# category 8)
    for (auto& kv : content->WorldWalls->Entries) {
        auto& wall = kv.second;
        if (wall.ID == 0 || wall.Price < 0) continue;
        UICatalogElement e;
        e.Special = UICatalogElement::SpecialType::Wallpaper;
        e.ResID = wall.ID; e.Price = (uint32_t)wall.Price; e.Name = wall.Name;
        _Specials.push_back(e);
    }
    // AddFloors (C# category 9; ids >= 65534 are pool/water tiles, category 5)
    for (auto& kv : content->WorldFloors->Entries) {
        auto& floor = kv.second;
        if (floor.ID == 0 || floor.ID >= 65534 || floor.Price < 0) continue;
        UICatalogElement e;
        e.Special = UICatalogElement::SpecialType::Floor;
        e.ResID = floor.ID; e.Price = (uint32_t)floor.Price; e.Name = floor.Name;
        _Specials.push_back(e);
    }
    // AddWallStyles (C# category 7): wall, picket fence, iron fence, privacy fence, banisters
    for (int i = 0; i < 5; i++) {
        auto style = content->WorldWalls->GetWallStyle(FSO::Content::WorldWallProvider::WallStyleIDs[i]);
        if (style == nullptr) continue;
        UICatalogElement e;
        e.Special = UICatalogElement::SpecialType::WallStyle;
        e.ResID = FSO::Content::WorldWallProvider::WallStyleIDs[i];
        e.Pattern = FSO::Content::WorldWallProvider::WallStylePatterns[i];
        e.Price = (uint32_t)std::max<int>(0, style->Price); e.Name = style->Name;
        _Specials.push_back(e);
    }
}

void UICatalog::Init(const std::string& cacheDir) {
    if (_Ready) return;
    std::vector<UICatalogElement> mods;
    for (int m = 0; m < 2; m++) {
        auto& list = m ? mods : _Objects;
        std::string path = cacheDir + (m ? "/catalog_mods.cache" : "/catalog.cache"), key = CacheKey(m != 0);
        if (m && Content::Get()->WorldObjects->CustomSignature == "0") break;
        if (LoadCache(path, key, list)) continue;
        Scan(m != 0, list);
        SaveCache(path, key, list);
        printf("[catalog] scanned %zu catalogue objects -> %s\n", list.size(), path.c_str());
    }
    _Objects.insert(_Objects.end(), mods.begin(), mods.end());
    AddSpecials();
    _Ready = true;
}

void UICatalog::UseLot(int house) {
    auto content = Content::Get();
    if (house >= 21 && house <= 39) LotKind = Lot::Downtown;
    else if (house >= 40 && house <= 49) LotKind = Lot::Vacation;
    else if (house >= 81 && house <= 89) LotKind = Lot::StudioTown;
    else if (house >= 90 && house <= 99) LotKind = Lot::MagicTown;
    else LotKind = content && content->Neighborhood && content->Neighborhood->GetZoning((int16_t)house) != 0 ? Lot::OldTown : Lot::Home;
}

// C# CatalogSorter: by price
void UICatalog::Sort(std::vector<const UICatalogElement*>& v) {
    std::stable_sort(v.begin(), v.end(), [](const UICatalogElement* a, const UICatalogElement* b) { return a->Price < b->Price; });
}

std::vector<const UICatalogElement*> UICatalog::ByFunction(int index, int subsort) const {
    std::vector<const UICatalogElement*> r;
    if (index < 0 || index > 7) return r;
    for (auto& e : _Objects) {
        if (!(e.FunctionFlags & FunctionBits[index])) continue;
        uint16_t sub = EffectiveSubsort(e);
        if (sub == 0) continue; // FIX(sims): not sold on this kind of lot
        if (subsort >= 0) {
            bool other = (sub & 0x0F) == 0;
            if (subsort == 4 ? !other : !(sub & (1 << subsort))) continue;
        }
        r.push_back(&e);
    }
    Sort(r);
    return r;
}

std::vector<const UICatalogElement*> UICatalog::ByRoom(int index) const {
    std::vector<const UICatalogElement*> r;
    if (index < 0 || index > 7) return r;
    for (auto& e : _Objects) if ((e.RoomFlags & RoomBits[index]) && e.FunctionFlags && EffectiveSubsort(e) != 0) r.push_back(&e); // FIX(sims)
    Sort(r);
    return r;
}

std::vector<const UICatalogElement*> UICatalog::ByBuildType(int type) const {
    std::vector<const UICatalogElement*> r;
    for (auto& e : _Objects) {
        if (e.FunctionFlags != 0 || e.BuildModeType != type) continue;
        // FIX(sims) #13: most build objects have no sort fields (sold everywhere). The few made for the towns (Downtown /
        // Magic Town plants, the Vacation awning) are not sold at home, those made for homes (Deluxe columns) not in town.
        // (Fireplaces only have the Vacation field and are sold at home too.)
        if (EffectiveSubsort(e) == 0 && (LotKind == Lot::Home ? e.TownSubsort[2] : e.Subsort) != 0) continue;
        r.push_back(&e);
    }
    Sort(r);
    return r;
}

std::vector<const UICatalogElement*> UICatalog::Wallpapers() const {
    std::vector<const UICatalogElement*> r;
    for (auto& e : _Specials) if (e.Special == UICatalogElement::SpecialType::Wallpaper) r.push_back(&e);
    Sort(r);
    return r;
}

std::vector<const UICatalogElement*> UICatalog::Floors() const {
    std::vector<const UICatalogElement*> r;
    for (auto& e : _Specials) if (e.Special == UICatalogElement::SpecialType::Floor) r.push_back(&e);
    Sort(r);
    return r;
}

std::vector<const UICatalogElement*> UICatalog::WallStyles() const {
    std::vector<const UICatalogElement*> r;
    for (auto& e : _Specials) if (e.Special == UICatalogElement::SpecialType::WallStyle) r.push_back(&e);
    return r; // C# order (wall, fences, banisters)
}

const UICatalogElement* UICatalog::ByGUID(uint32_t guid) const {
    for (auto& e : _Objects) if (e.GUID == guid) return &e;
    return nullptr;
}

// ---------------------------------------------------------------- details

static void IconFromSPR(FSO::Files::Formats::IFF::Chunks::SPR* spr, int frame, Canvas& out) {
    if (spr == nullptr || frame >= (int)spr->Frames.size()) return;
    auto& f = spr->Frames[(size_t)frame];
    auto data = f->ExpandColors(); // FIX(sims): palettised frames
    if (f->Width <= 0 || data.size() < (size_t)f->Width * f->Height) return;
    out.Resize(f->Width, f->Height);
    for (size_t i = 0; i < out.Px.size(); i++) out.Px[i] = data[i].PackedValue();
}

static void IconFromSPR2(FSO::Files::Formats::IFF::Chunks::SPR2* spr, Canvas& out) {
    if (spr == nullptr || spr->Frames.empty()) return;
    auto& f = spr->Frames[0];
    f->DecodeIfRequired();
    if (f->Width <= 0 || !f->HasColor() || f->PalData.size() + f->PixelData.size() < (size_t)f->Width * f->Height) return;
    out.Resize(f->Width, f->Height);
    for (size_t i = 0; i < out.Px.size(); i++) out.Px[i] = f->ColorAt(i).PackedValue(); // FIX(sims): palettised frames
}

/// FIX(sims) #13: some thirty objects (Makin' Magic doors and signs, golf courses, a few Vacation / Superstar ones) have no
/// catalogue picture in the game's files: draw them from their own sprites, all tiles of a big object, medium zoom.
static void IconFromObject(FSO::Files::Formats::IFF::IffFile& iff, uint32_t guid, Canvas& out) {
    using namespace FSO::Files::Formats::IFF::Chunks;
    const uint32_t direction = 0x10, zoom = 2; // as the catalogue pictures: seen from the front left
    const int tileW = 32, tileH = 16;          // half a tile at medium zoom
    struct Part { int X, Y; OBJD* Obj; };
    std::vector<Part> parts;
    auto objs = iff.List<OBJD>();
    OBJD* self = nullptr;
    for (auto o : objs) if (o->GUID == guid) self = o;
    if (self == nullptr) return;
    for (auto o : objs) {
        if (self->MasterID == 0 ? o != self : (o->MasterID != self->MasterID || o->SubIndex < 0)) continue;
        parts.push_back({ self->MasterID ? (int)(int8_t)(o->SubIndex >> 8) : 0, self->MasterID ? (int)(int8_t)(o->SubIndex & 0xFF) : 0, o });
    }
    std::stable_sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.X + a.Y < b.X + b.Y; });
    struct Blit { int X, Y; SPR2Frame* F; bool Flip; };
    std::vector<Blit> blits;
    int x0 = 1 << 20, y0 = 1 << 20, x1 = -(1 << 20), y1 = -(1 << 20);
    for (auto& p : parts) {
        auto group = iff.Get<DGRP>(p.Obj->BaseGraphicID);
        if (group == nullptr) continue;
        for (auto& img : group->Images) {
            if (img.Direction != direction || img.Zoom != zoom) continue;
            for (auto& s : img.Sprites) {
                auto spr = iff.Get<SPR2>((uint16_t)s.SpriteID);
                if (spr == nullptr || s.SpriteFrameIndex >= spr->Frames.size()) continue;
                auto f = spr->Frames[s.SpriteFrameIndex].get();
                f->DecodeIfRequired();
                if (f->Width <= 0 || f->Height <= 0 || !f->HasColor()) continue;
                Blit b{ (p.X - p.Y) * tileW + (int)s.SpriteOffset.X, (p.X + p.Y) * tileH - f->Height + (int)s.SpriteOffset.Y, f, s.Flip() };
                blits.push_back(b);
                x0 = std::min(x0, b.X); y0 = std::min(y0, b.Y); x1 = std::max(x1, b.X + (int)f->Width); y1 = std::max(y1, b.Y + (int)f->Height);
            }
        }
    }
    if (blits.empty() || x1 - x0 > 1024 || y1 - y0 > 1024) return;
    // a square, so the picture keeps its proportions on the button
    int side = std::max(x1 - x0, y1 - y0);
    Canvas all;
    all.Resize(side, side);
    for (auto& p : all.Px) p = 0;
    int ox = (side - (x1 - x0)) / 2 - x0, oy = (side - (y1 - y0)) / 2 - y0;
    int cx0 = side, cy0 = side, cx1 = 0, cy1 = 0;
    for (auto& b : blits)
        for (int y = 0; y < b.F->Height; y++)
            for (int x = 0; x < b.F->Width; x++) {
                size_t i = (size_t)(y * b.F->Width + (b.Flip ? b.F->Width - 1 - x : x));
                if (i >= b.F->PalData.size() + b.F->PixelData.size()) continue;
                auto c = b.F->ColorAt(i);
                if (c.A < 128) continue;
                c.A = 255;
                int px = b.X + ox + x, py = b.Y + oy + y;
                all.Px[(size_t)py * side + px] = c.PackedValue();
                cx0 = std::min(cx0, px); cy0 = std::min(cy0, py); cx1 = std::max(cx1, px + 1); cy1 = std::max(cy1, py + 1);
            }
    if (cx1 <= cx0) return;
    int s = std::max(cx1 - cx0, cy1 - cy0), sx = (cx0 + cx1 - s) / 2, sy = (cy0 + cy1 - s) / 2;
    const int size = 37;
    out.Resize(size, size);
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        // box filter over the opaque pixels
        int ax = sx + x * s / size, bx = std::max(ax + 1, sx + (x + 1) * s / size), ay = sy + y * s / size, by = std::max(ay + 1, sy + (y + 1) * s / size);
        uint32_t r = 0, g = 0, b = 0, n = 0, t = 0;
        for (int yy = ay; yy < by; yy++) for (int xx = ax; xx < bx; xx++) {
            t++;
            if (xx < 0 || yy < 0 || xx >= side || yy >= side) continue;
            uint32_t p = all.Px[(size_t)yy * side + xx];
            if (!(p >> 24)) continue;
            r += p & 255; g += (p >> 8) & 255; b += (p >> 16) & 255; n++;
        }
        out.Px[(size_t)y * size + x] = n * 2 >= t && n ? (0xFF000000u | (b / n) << 16 | (g / n) << 8 | (r / n)) : 0;
    }
}

const UICatalog::Details& UICatalog::GetDetails(const UICatalogElement& e) {
    uint64_t key = (e.Special == UICatalogElement::SpecialType::None) ? (uint64_t)e.GUID : (((uint64_t)e.Special << 32) | e.ResID);
    auto it = _Details.find(key);
    if (it != _Details.end()) return it->second;
    Details& d = _Details[key];
    _DetailOrder.push_back(key);
    d.Loaded = true;
    d.Name = e.Name;
    auto content = Content::Get();
    using namespace FSO::Files::Formats::IFF;
    switch (e.Special) {
        case UICatalogElement::SpecialType::None: {
            // TS1(sims): only the resource map + the CTSS / BMP_ chunks are read (not the whole object file)
            std::string path;
            int64_t base = 0, len = 0;
            if (!ElementFile(e, path, base, len)) break;
            IffFile iff;
            try { iff.ReadFromFile(path, base, (uint32_t)len, true); } catch (...) { break; }
            Chunks::CTSS* ctss = nullptr;
            try { ctss = iff.Get<Chunks::CTSS>(e.CatalogStringsID); } catch (...) { ctss = nullptr; }
            if (ctss != nullptr) {
                auto n = ctss->GetString(0), desc = ctss->GetString(1);
                if (!n.empty()) d.Name = n;
                d.Description = desc;
            }
            Chunks::BMP* bmp = nullptr;
            try { bmp = iff.Get<Chunks::BMP>(e.CatalogStringsID); } catch (...) { bmp = nullptr; }
            if (bmp != nullptr && UIGraphics::DecodeBMP(bmp->GetData(), d.Icon) && !d.Icon.Px.empty()) {
                // catalogue icons also key on their corner colour (App IconFor)
                uint32_t keyc = d.Icon.Px[0] & 0x00FFFFFFu;
                if (d.Icon.Px[0] >> 24) for (auto& p : d.Icon.Px) if ((p & 0x00FFFFFFu) == keyc) p = 0;
                // FIX(sims) FB1: a TS1 catalogue BMP_ holds the button frames side by side (74x37 = normal | active;
                // wider than 2:1 = four frames). FreeSO UICatalogItem draws one frame (Width/2 or Width/4, the active one
                // when selected / hovered); the whole strip was drawn, so every item showed its picture twice.
                const Canvas& all = d.Icon;
                int frames = (all.Height > 0 && all.Width / all.Height > 2) ? 4 : (all.Height > 48 || all.Width == all.Height) ? 1 : 2;
                if (frames > 1) {
                    int fw = all.Width / frames;
                    Canvas f0(fw, all.Height), f1(fw, all.Height);
                    for (int y = 0; y < all.Height; y++)
                        for (int x = 0; x < fw; x++) {
                            f0.Px[(size_t)y * fw + x] = all.Px[(size_t)y * all.Width + x];
                            f1.Px[(size_t)y * fw + x] = all.Px[(size_t)y * all.Width + fw + x];
                        }
                    d.IconActive = std::move(f1);
                    d.Icon = std::move(f0);
                }
            }
            if (d.Icon.Px.empty()) { try { IconFromObject(iff, e.GUID, d.Icon); } catch (...) { d.Icon = Canvas(); } }
            break;
        }
        case UICatalogElement::SpecialType::Wallpaper: {
            auto it2 = content->WorldWalls->Entries.find(e.ResID);
            if (it2 != content->WorldWalls->Entries.end()) d.Description = it2->second.Description;
            // C# GetWallThumb: medium zoom sprite, frame 2
            auto wall = content->WorldWalls->Get(e.ResID, true);
            if (wall != nullptr) IconFromSPR(wall->Medium ? wall->Medium : wall->Far, 2, d.Icon);
            break;
        }
        case UICatalogElement::SpecialType::Floor: {
            auto it2 = content->WorldFloors->Entries.find(e.ResID);
            if (it2 != content->WorldFloors->Entries.end()) d.Description = it2->second.Description;
            // C# GetFloorThumb: near zoom, frame 0
            auto floor = content->WorldFloors->Get(e.ResID, true);
            if (floor != nullptr) IconFromSPR2(floor->Near ? floor->Near : floor->Medium, d.Icon);
            break;
        }
        case UICatalogElement::SpecialType::WallStyle: {
            auto style = content->WorldWalls->GetWallStyle(e.ResID);
            if (style != nullptr) {
                d.Description = style->Description;
                // TS1(sims): the catalogue picture of a wall style is walls.iff BMP_ <style id> ("Catalog"), the
                // wallpapers' are BMP_ 512 + id; the walls-up sprite is the fallback
                auto wg = content->WorldWalls->Globals();
                auto bmp = wg ? wg->Get<Chunks::BMP>(e.ResID) : nullptr;
                if (!(bmp != nullptr && UIGraphics::DecodeBMP(bmp->GetData(), d.Icon) && !d.Icon.Px.empty())) {
                    d.Icon = Canvas();
                    IconFromSPR(style->WallsUpMedium ? style->WallsUpMedium : style->WallsUpFar, 0, d.Icon);
                } else {
                    uint32_t keyc = d.Icon.Px[0] & 0x00FFFFFFu; // corner colour key like object catalogue icons
                    for (auto& p : d.Icon.Px) if ((p & 0x00FFFFFFu) == keyc) p = 0;
                }
            }
            break;
        }
    }
    d.Name = ToLatin1(d.Name);
    // FIX(sims) REL: some catalogue names end in a line break ("Precarious Designs D.I.Y. Bookshelf\r\n"), drawn as "??"
    while (!d.Name.empty() && (unsigned char)d.Name.back() <= 32) d.Name.pop_back();
    d.Description = ToLatin1(d.Description);
    return d;
}

void UICatalog::TrimDetails(size_t keep) {
    while (_DetailOrder.size() > keep) {
        _Details.erase(_DetailOrder.front());
        _DetailOrder.erase(_DetailOrder.begin());
    }
}

}
