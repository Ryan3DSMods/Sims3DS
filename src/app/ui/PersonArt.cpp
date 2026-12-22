/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims app — see PersonArt.h
#include "app/ui/PersonArt.h"
#include <cctype>
#include <cstring>
#include <map>
#include <memory>
#include "app/Font.h"
#include "app/cas/CASSimPreview.h"
#include "app/cas/CASFamilyWriter.h"
#include "app/ui/UIGraphics.h"
#include "content/ContentManager.h"
#include "content/TS1SimDesc.h"
#include "files/formats/iff/IffFile.h"
#include "files/formats/iff/chunks/BMP.h"
#include "files/formats/iff/chunks/CTSS.h"
#include "files/formats/iff/chunks/OBJD.h"
#include "files/formats/iff/chunks/STR.h"

namespace simapp { namespace PersonArt {

using namespace FSO::Files::Formats::IFF::Chunks;

namespace {
struct Entry { std::unique_ptr<Canvas> Faces[3], Rel[5]; bool FacesTried = false, RelTried = false; };
std::map<uint32_t, Entry> g_People;

std::string Lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }

FSO::Content::GameObject* ObjectOf(uint32_t guid) {
    auto content = FSO::Content::Content::Get();
    auto obj = (content && guid) ? content->WorldObjects->Get(guid, true) : nullptr;
    return (obj && obj->OBJ && obj->Resource) ? obj : nullptr;
}
bool Decode(FSO::Content::GameObject* obj, uint16_t id, Canvas& out) {
    BMP* bmp = nullptr;
    try { bmp = obj->Resource->Get<BMP>(id); } catch (...) { return false; }
    if (bmp == nullptr || !UIGraphics::DecodeBMP(bmp->GetData(), out) || out.Px.empty()) return false;
    for (auto& p : out.Px) p |= 0xFF000000u;
    return true;
}
void Split(const Canvas& all, int n, std::unique_ptr<Canvas>* out) {
    int fw = all.Width / n;
    if (fw <= 0) return;
    for (int k = 0; k < n; k++) {
        out[k].reset(new Canvas(fw, all.Height));
        for (int y = 0; y < all.Height; y++)
            for (int x = 0; x < fw; x++) out[k]->Px[(size_t)y * fw + x] = all.Px[(size_t)y * all.Width + k * fw + x];
    }
}
std::string Kind(FSO::Content::GameObject* obj) {
    auto str = obj->Resource->Get<STR>(200);
    return (str && str->Length() > 0) ? Lower(str->GetString(0)) : std::string();
}
/// The portraits Create-A-Sim would save, from the body strings (STR# 200).
bool Render(FSO::Content::GameObject* obj, cas::CASPortraits& p) {
    using namespace FSO::Content::TS1::CAS;
    auto str = obj->Resource->Get<STR>(200);
    if (str == nullptr) return false;
    auto bs = [&](int i) { return i < str->Length() ? str->GetString(i) : std::string(); };
    auto split = [](const std::string& v, const char* key, CASOutfit& o) {
        auto c = v.find(','); auto k = v.find(key);
        if (c == std::string::npos || k == std::string::npos) return;
        o.Mesh = Lower(v.substr(0, c)); o.Texture = Lower(v.substr(k + strlen(key)));
    };
    auto kind = Kind(obj);
    if (kind == "dog" || kind == "cat" || kind == "kat") return false;
    CASSimDesc d;
    d.Age = kind == "child" ? CASAge::Child : CASAge::Adult;
    d.Gender = bs(12) == "male" ? CASGender::Male : CASGender::Female;
    auto skin = bs(14);
    d.Skin = skin == "drk" ? CASSkin::Dark : (skin == "med" ? CASSkin::Medium : CASSkin::Light);
    split(bs(1), "BODY=", d.Body);
    split(bs(2), "HEAD-HEAD=", d.Head);
    if (d.Head.Empty() || d.Body.Empty()) return false;
    cas::CASSimPreview preview;
    preview.Set(d);
    if (!preview.Valid()) return false;
    preview.RenderPortraits(p);
    return p.Faces.Width >= 3;
}
}

std::string Name(uint32_t guid) {
    auto obj = ObjectOf(guid);
    if (obj == nullptr) return "";
    auto ctss = obj->Resource->Get<CTSS>(obj->OBJ->CatalogStringsID);
    return ctss ? ToLatin1(ctss->GetString(0)) : std::string();
}

bool IsPet(uint32_t guid) {
    auto obj = ObjectOf(guid);
    if (obj == nullptr) return false;
    auto k = Kind(obj);
    return k == "dog" || k == "cat" || k == "kat";
}

const Canvas* Face(uint32_t guid, int frame) {
    frame = frame < 0 || frame > 2 ? 0 : frame;
    auto& e = g_People[guid];
    if (!e.FacesTried) {
        e.FacesTried = true;
        if (auto obj = ObjectOf(guid)) {
            Canvas all;
            cas::CASPortraits p;
            if (Decode(obj, 2002, all) && all.Width >= 3) Split(all, 3, e.Faces);
            else if (Decode(obj, 2004, all)) for (auto& f : e.Faces) f.reset(new Canvas(all)); // 25x25 thumbnail
            else if (Render(obj, p)) { Split(p.Faces, 3, e.Faces); if (!e.RelTried) { e.RelTried = true; Split(p.RelImages, 5, e.Rel); } }
        }
    }
    return e.Faces[frame].get();
}

const Canvas* Relation(uint32_t guid, int band) {
    band = band < 0 ? 0 : band > 4 ? 4 : band;
    auto& e = g_People[guid];
    if (!e.RelTried) {
        e.RelTried = true;
        if (auto obj = ObjectOf(guid)) {
            Canvas all;
            cas::CASPortraits p;
            if (Decode(obj, 2003, all) && all.Width >= 5) Split(all, 5, e.Rel);
            else if (Render(obj, p)) Split(p.RelImages, 5, e.Rel);
        }
    }
    if (e.Rel[band]) return e.Rel[band].get();
    return Face(guid, 0);
}

void Clear() { g_People.clear(); }

}}
