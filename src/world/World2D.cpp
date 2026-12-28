/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// FSO.LotView.World2D (World/World2D.cs)
#include "world/World2D.h"
#include "world/World.h"
#include "world/WorldState.h"
#include "world/model/Blueprint.h"
#include "world/utils/_2DWorldBatch.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_set>
#include <limits>
#include <map>
#include <functional>
#include <cstring>
#include <algorithm>

namespace FSO { namespace LotView {

using namespace FSO::LotView::Model;
using namespace FSO::LotView::Components;

static WorldObjectRenderInfo* GetRenderInfo(WorldComponent* component) {
    auto obj = dynamic_cast<ObjectComponent*>(component);
    return (obj == nullptr) ? nullptr : &obj->renderInfo;
}

void World2D::PreDraw(WorldState& state) {
    if (Blueprint == nullptr) return;
    auto pxOffset = state.WorldSpace.GetScreenOffset();
    pxOffset = st::Vector2(-pxOffset.X, -pxOffset.Y);
    auto& damage = Blueprint->Damage;
    auto _2d = state._2D;

    /**
     * Tasks:
     *  If zoom or rotation has changed, redraw all static layers
     *  If scroll has changed, redraw static layer if the scroll is outwith the buffered region
     *  If architecture has changed, redraw appropriate static layer
     *  If there is a new object in the static layer, redraw the static layer
     *  If an objects in the static layer has changed, redraw the static layer and move the object to the dynamic layer
     *  If wall visibility has changed, redraw wall layer (should think about how this works with breakthrough wall mode
     */

    auto redrawStaticObjects = false;
    auto redrawFloor = false;
    auto redrawWall = false;

    auto recacheWalls = false;
    auto recacheFloors = false;
    auto recacheTerrain = false;
    auto recacheObjects = false;
    bool relight = false;
    bool cutChanged = false;
    bool tilesChanged = false;
    std::vector<st::Rectangle> objDirty; // FSO_CPP: world-pixel areas of the static object layer to redraw

    if (TicksSinceLight++ > 60 * 4) damage.push_back(BlueprintDamage(BlueprintDamageType::LIGHTING_CHANGED));

    // FSO_CPP: damage can reference components the VM has deleted since (C# keeps them alive via the GC).
    // FIX(sims) speed: the list is made when the first damage needs it (it was made for every picture, 1000 objects)
    std::unordered_set<WorldComponent*> liveSet;
    bool haveLive = false;
    auto live = [&](WorldComponent* c) {
        if (!haveLive) { haveLive = true; liveSet.reserve(Blueprint->Objects.size()); liveSet.insert(Blueprint->Objects.begin(), Blueprint->Objects.end()); }
        return liveSet.count(c) != 0;
    };

    WorldObjectRenderInfo* info = nullptr;
    for (auto& item : damage) {
        switch (item.Type) {
            case BlueprintDamageType::ROTATE:
            case BlueprintDamageType::ZOOM:
            case BlueprintDamageType::LEVEL_CHANGED:
                recacheObjects = true;
                recacheWalls = true;
                recacheFloors = true;
                recacheTerrain = true;
                break;
            case BlueprintDamageType::SCROLL:
                // FSO_CPP: handled below by shifting the layers (see World2D.h)
                break;
            case BlueprintDamageType::PRECISE_ZOOM:
                redrawFloor = redrawWall = redrawStaticObjects = true;
                break;
            case BlueprintDamageType::LIGHTING_CHANGED: {
                Blueprint->GenerateRoomLights();
                state.OutsideColor = Blueprint->RoomColors[1];
                _2d->AmbientLight = Blueprint->RoomColors.data();
                TicksSinceLight = 0;
                // FSO_CPP: C# re-renders the static layers on every lighting tick (every 4s); on the CPU that is
                // expensive, so only do it when a room colour actually changed.
                bool changed = LastRoomColors.size() != Blueprint->Light.size() + 1;
                if (!changed) {
                    for (size_t i = 0; i < Blueprint->Light.size(); i++)
                        if (LastRoomColors[i] != Blueprint->RoomColors[i].PackedValue()) { changed = true; break; }
                }
                if (state.OutsideColor.PackedValue() != LastOutside) changed = true;
                if (changed) {
                    LastRoomColors.resize(Blueprint->Light.size() + 1);
                    for (size_t i = 0; i < Blueprint->Light.size(); i++) LastRoomColors[i] = Blueprint->RoomColors[i].PackedValue();
                    LastOutside = state.OutsideColor.PackedValue();
                    // FSO_CPP: the static layers hold unlit colour + room ids, only the composite is rebuilt
                    relight = true;
                }
                break;
            }
            case BlueprintDamageType::OBJECT_MOVE:
            case BlueprintDamageType::OBJECT_GRAPHIC_CHANGE: {
                /** Redraw if its in static layer **/
                if (item.Component == nullptr || !live(item.Component)) {
                    // removed object: it may still be painted in the static layer
                    // FSO_CPP: only the area it covered is redrawn (C# redrew the whole layer)
                    if (item.Component != nullptr) TakeStaticBounds(item.Component, objDirty, recacheObjects);
                    break;
                }
                info = GetRenderInfo(item.Component);
                if (info != nullptr && info->Layer == WorldObjectRenderLayer::STATIC) {
                    TakeStaticBounds(item.Component, objDirty, recacheObjects);
                    info->Layer = WorldObjectRenderLayer::DYNAMIC;
                }
                if (auto oc = dynamic_cast<ObjectComponent*>(item.Component)) oc->DynamicCounter = 0;
                break;
            }
            case BlueprintDamageType::OBJECT_RETURN_TO_STATIC:
                if (item.Component == nullptr || !live(item.Component)) break;
                info = GetRenderInfo(item.Component);
                if (info != nullptr && info->Layer == WorldObjectRenderLayer::DYNAMIC) {
                    info->Layer = WorldObjectRenderLayer::STATIC;
                    if (auto oc = dynamic_cast<ObjectComponent*>(item.Component)) {
                        auto r = ObjectScreenBounds(oc, state);
                        if (r.Width > 0) objDirty.push_back(r); // empty sprite: nothing to paint
                    } else recacheObjects = true;
                }
                break;
            case BlueprintDamageType::WALL_CUT_CHANGED:
                cutChanged = true; // FSO_CPP: resolved after the loop (only the changed walls when possible)
                break;
            case BlueprintDamageType::ROOF_STYLE_CHANGED:
                Blueprint->RoofComp.StyleDirty = true;
                if (state.DrawRoofs) recacheWalls = true; // the roof is part of the wall layer
                break;
            case BlueprintDamageType::ROOM_CHANGED:
                Blueprint->RoofComp.ShapeDirty = true;
                if (state.DrawRoofs) recacheWalls = true;
                break;
            case BlueprintDamageType::TILES_CHANGED:
                // FIX(sims) SMOOTH: resolved after the loop. The roof covers it, or (Level 1 = a real change) the tiles an upper
                // floor can be built on: all of it, as before.
                tilesChanged = true;
                if (state.DrawRoofs || (item.Level > 0 && state.Level() > 1)) recacheFloors = recacheWalls = true;
                break;
            case BlueprintDamageType::FLOOR_CHANGED:
            case BlueprintDamageType::WALL_CHANGED:
                recacheTerrain = true;
                recacheFloors = true;
                recacheWalls = true;
                Blueprint->RoofComp.ShapeDirty = true;
                break;
        }
        if (getenv("WORLD_DAMAGE")) printf("damage %d -> floor %d wall %d obj %d\n", (int)item.Type, (int)(recacheFloors || recacheTerrain), (int)recacheWalls, (int)recacheObjects);
        if (recacheFloors || recacheTerrain) redrawFloor = true;
        if (recacheWalls) redrawWall = true;
        if (recacheObjects) redrawStaticObjects = true;
    }
    damage.clear();
    std::vector<st::Rectangle> floorRects, wallRects; // world pixels of the tiles that changed
    if (tilesChanged && !(redrawFloor && redrawWall)) TileDirtyRects(state, floorRects, wallRects);
    Blueprint->ChangedTiles.clear();
    std::vector<st::Rectangle> cutRects; // world pixels (independent of the buffer)
    if (cutChanged && !redrawWall) {
        if (!CutDirtyRects(state, cutRects)) redrawWall = true;
        if (getenv("WORLD_DAMAGE")) printf("cut change: %d columns, full %d\n", (int)cutRects.size(), (int)redrawWall);
    }
    if (redrawWall || !cutRects.empty()) { LastCut = Blueprint->Cutaway; LastCutLevel = state.Level(); }
    // FSO_CPP: World3D drew the roof every frame when State.DrawRoofs; here it lives in the cached wall layer.
    if (Blueprint->Terrain && Blueprint->Terrain->DrawGrid != LastGrid) { LastGrid = Blueprint->Terrain->DrawGrid; redrawFloor = true; }
    if (state.DrawRoofs != LastDrawRoofs) { LastDrawRoofs = state.DrawRoofs; redrawWall = true; }

    if (_2d->AmbientLight == nullptr) _2d->AmbientLight = Blueprint->RoomColors.data();

    if (recacheTerrain && Blueprint->Terrain)
        Blueprint->Terrain->RegenTerrain(state, Blueprint);

    int32_t bw = (int32_t)state.WorldSpace.WorldPxWidth + SCROLL_BUFFER, bh = (int32_t)state.WorldSpace.WorldPxHeight + SCROLL_BUFFER;
    bool sizeChanged = Composite.Width != bw || Composite.Height != bh;
    auto newOrigin = GetBufferOrigin(pxOffset);
    bool anyInvalid = !StaticFloor.Valid || !StaticWall.Valid || !StaticObjects.Valid || !CompositeValid || !HaveOrigin;
    static const bool always = getenv("WORLD_REDRAW_ALL") != nullptr; // tests: no caching, the reference picture
    if (always) anyInvalid = true;
    if (sizeChanged || anyInvalid) {
        redrawFloor = redrawWall = redrawStaticObjects = true;
        HaveOrigin = false;
    }
    bool redraw[3] = { redrawFloor, redrawWall, redrawStaticObjects };
    bool compositeAll = sizeChanged || anyInvalid || redrawFloor || redrawWall || redrawStaticObjects || relight;
    AmbientLight = Blueprint->RoomColors.data();
    OutsideLight = state.OutsideColor;
    if (OutsideLight.A == 0) OutsideLight = st::Color::White();
    if (sizeChanged) {
        // FIX(sims) SMOOTH: room to scroll 96 rows before a plane is copied, each plane at another moment
        size_t slack = (size_t)bw * (size_t)World::SlackRows;
        Framebuffer* fbs[4] = { &StaticFloor.Buffer, &StaticWall.Buffer, &StaticObjects.Buffer, &Composite };
        for (int i = 0; i < 4; i++) {
            fbs[i]->Color.SetSlack(slack, 1 + i * 4);
            fbs[i]->Depth.SetSlack(slack, 2 + i * 4);
            fbs[i]->Room.SetSlack(slack, 3 + i * 4);
        }
        Composite.Resize(bw, bh);
    }

    // scrolling: shift the cached pixels, render only what scrolled in
    std::vector<st::Rectangle> strips;
    if (HaveOrigin && newOrigin != Origin) {
        int32_t sx = (int32_t)(Origin.X - newOrigin.X), sy = (int32_t)(Origin.Y - newOrigin.Y);
        if (std::abs(sx) >= bw / 2 || std::abs(sy) >= bh / 2) {
            redraw[0] = redraw[1] = redraw[2] = true;
            compositeAll = true;
        } else {
            for (int l = 0; l < 3; l++) if (!redraw[l]) ShiftBuffer(LayerBuffer(l).Buffer, sx, sy);
            if (!compositeAll) ShiftBuffer(Composite, sx, sy);
            if (sx > 0) strips.push_back(st::Rectangle(0, 0, sx, bh));
            else if (sx < 0) strips.push_back(st::Rectangle(bw + sx, 0, -sx, bh));
            // FIX(sims) SMOOTH: without the corner the first strip has drawn already
            int32_t hx = std::max<int32_t>(0, sx), hw = bw - std::abs(sx);
            if (sy > 0) strips.push_back(st::Rectangle(hx, 0, hw, sy));
            else if (sy < 0) strips.push_back(st::Rectangle(hx, bh + sy, hw, -sy));
        }
    }
    Origin = newOrigin;
    HaveOrigin = true;
    for (int l = 0; l < 3; l++) {
        auto& buf = LayerBuffer(l);
        buf.PxOffset = Origin;
        buf.WorldPosition = st::Vector3(state.CenterTile().X, state.CenterTile().Y, 0);
    }

    for (int l = 0; l < 3; l++) {
        if (redraw[l]) { RenderLayer(l, state, nullptr); StaticRedraws++; }
        else if (!strips.empty()) {
            RenderLayer(l, state, &strips);
            for (auto& r : strips) { StripRedraws++; StripPixels += (int64_t)r.Width * r.Height; }
        }
    }
    if (!compositeAll) for (auto& r : strips) BuildComposite(r);
    // world pixels -> the part of a rect inside the buffer
    auto inBuffer = [&](const st::Rectangle& w, int32_t m, st::Rectangle& r) {
        int32_t x0 = std::max<int32_t>(0, w.X - (int32_t)Origin.X - m), y0 = std::max<int32_t>(0, w.Y - (int32_t)Origin.Y - m);
        int32_t x1 = std::min<int32_t>(bw, w.X + w.Width - (int32_t)Origin.X + m), y1 = std::min<int32_t>(bh, w.Y + w.Height - (int32_t)Origin.Y + m);
        r = st::Rectangle(x0, y0, x1 - x0, y1 - y0);
        return x1 > x0 && y1 > y0;
    };
    auto drawTiles = [&](int layer, const std::vector<st::Rectangle>& world) {
        if (redraw[layer] || world.empty()) return;
        std::vector<st::Rectangle> rects;
        st::Rectangle r;
        int64_t area = 0;
        for (auto& w : world) if (inBuffer(w, 0, r)) { rects.push_back(r); area += (int64_t)r.Width * r.Height; }
        if (rects.empty()) return;
        DirtyRedraws++;
        RenderLayer(layer, state, &rects);
        StripPixels += area;
        if (!compositeAll) for (auto& q : rects) BuildComposite(q);
    };
    drawTiles(FLOOR, floorRects);
    drawTiles(WALL, wallRects);
    if (redraw[WALL]) CutPending.clear();
    else if (!cutRects.empty() || !CutPending.empty()) {
        // a new change first: it is where the pointer is
        for (auto& p : CutPending) {
            bool covered = false;
            for (auto& c : cutRects) covered = covered || (p.X >= c.X && p.Y >= c.Y && p.X + p.Width <= c.X + c.Width && p.Y + p.Height <= c.Y + c.Height);
            if (!covered) cutRects.push_back(p);
        }
        CutPending.clear();
        static const int32_t budget = getenv("WORLD_CUT_ATONCE") ? 0x7FFFFFFF : CUT_BUDGET; // (tests)
        int32_t used = 0;
        std::vector<st::Rectangle> rects;
        st::Rectangle r;
        for (auto w : cutRects) {
            // wide areas in pieces
            while (w.Width > 0) {
                st::Rectangle piece(w.X, w.Y, std::min<int32_t>(32, w.Width), w.Height);
                if (used >= budget) { CutPending.push_back(w); break; }
                if (inBuffer(piece, 0, r)) { rects.push_back(r); used += r.Width * r.Height; }
                w = st::Rectangle(w.X + piece.Width, w.Y, w.Width - piece.Width, w.Height);
            }
        }
        if (!rects.empty()) {
            RenderLayer(WALL, state, &rects); DirtyRedraws++;
            for (auto& q : rects) { StripPixels += (int64_t)q.Width * q.Height; if (!compositeAll) BuildComposite(q); }
        }
    }
    if (!redraw[OBJECTS] && !objDirty.empty()) {
        int64_t area = 0;
        std::vector<st::Rectangle> rects;
        for (auto& w : objDirty) {
            st::Rectangle r;
            if (!inBuffer(w, 2, r)) continue;
            rects.push_back(r);
            area += (int64_t)r.Width * r.Height;
        }
        if (area * 2 > (int64_t)bw * bh) {
            RenderLayer(OBJECTS, state, nullptr); StaticRedraws++;
            if (!compositeAll) BuildComposite(st::Rectangle(0, 0, bw, bh));
        } else {
            for (auto& r : rects) {
                std::vector<st::Rectangle> one(1, r); // (they can overlap: one after the other)
                RenderLayer(OBJECTS, state, &one); DirtyRedraws++; StripPixels += (int64_t)r.Width * r.Height;
                if (!compositeAll) BuildComposite(r);
            }
        }
    }
    // FIX(sims) SMOOTH: last: before, areas drawn anew in the frame the light changed in were missing from it
    if (compositeAll) BuildComposite(st::Rectangle(0, 0, bw, bh));
    CompositeValid = true;
    _2d->Target = nullptr;
}

// FIX(sims) SMOOTH: an area as columns of 16 pixels, each as high as what was added to it. Walls and rows of tiles run
// diagonally over the screen: one box around them is mostly made of things that did not change.
struct ColumnArea {
    static const int32_t COLUMN = 16;
    std::map<int32_t, std::pair<int32_t, int32_t>> Columns; // column -> top, bottom
    void Add(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
        for (int32_t c = (int32_t)std::floor(x0 / (float)COLUMN); c * COLUMN < x1; c++) {
            auto it = Columns.find(c);
            if (it == Columns.end()) Columns[c] = { y0, y1 };
            else { it->second.first = std::min(it->second.first, y0); it->second.second = std::max(it->second.second, y1); }
        }
    }
    void Rects(std::vector<st::Rectangle>& out) const {
        for (auto& c : Columns) {
            // the same height as the column before (nearly): one rect
            if (!out.empty()) {
                auto& r = out.back();
                if (r.X + r.Width == c.first * COLUMN && std::abs(r.Y - c.second.first) <= 8 && std::abs(r.Y + r.Height - c.second.second) <= 8) {
                    int32_t y0 = std::min(r.Y, c.second.first), y1 = std::max(r.Y + r.Height, c.second.second);
                    r = st::Rectangle(r.X, y0, r.Width + COLUMN, y1 - y0);
                    continue;
                }
            }
            out.push_back(st::Rectangle(c.first * COLUMN, c.second.first, COLUMN, c.second.second - c.second.first));
        }
    }
    /// The walls of a tile. Same space as ObjectScreenBounds (GetScreenFromTile, buffer pixel = value - Origin).
    void AddWall(WorldState& state, const FSO::LotView::Model::Blueprint& bp, int tx, int ty, int level) {
        auto& ws = state.WorldSpace;
        int32_t m = (int32_t)(ws.TilePxWidth / 4); // end caps reach a little over the tile
        auto p = ws.GetScreenFromTile(st::Vector3((float)tx, (float)ty, (level - 1) * 2.95f + bp.GetAltitude(tx, ty)));
        Add((int32_t)std::floor(p.X) - m, (int32_t)std::floor(p.Y), (int32_t)std::ceil(p.X + ws.CadgeWidth) + m, (int32_t)std::ceil(p.Y + ws.CadgeHeight + ws.TilePxHeight / 2));
    }
    void AddFloor(WorldState& state, const FSO::LotView::Model::Blueprint& bp, int tx, int ty, int level) {
        auto& ws = state.WorldSpace;
        auto p = ws.GetScreenFromTile(st::Vector3((float)tx, (float)ty, (level - 1) * 2.95f + bp.GetAltitude(tx, ty)));
        Add((int32_t)std::floor(p.X), (int32_t)std::floor(p.Y + ws.CadgeHeight - 1.5f * ws.TilePxHeight), (int32_t)std::ceil(p.X + ws.CadgeWidth), (int32_t)std::ceil(p.Y + ws.CadgeHeight) + 2);
    }
};

// FSO_CPP: world-pixel bounds of the walls whose cut changed since the wall layer was rendered. A tile's walls (and
// the junctions/end caps its neighbours draw) lie within the tiles around it, from the floor of the current level up
// to wall height. Returns false when the whole layer should be redrawn (no previous cut, level change).
// FIX(sims) SMOOTH: only the walls that really look different (WallComponent::ChangedTiles), as columns, each as high as
// those walls. The walls of a room run diagonally over the screen: one box around every tile of the room was often larger
// than the view, for every step of the view or the pointer.
bool World2D::CutDirtyRects(WorldState& state, std::vector<st::Rectangle>& out) {
    out.clear();
    auto& cut = Blueprint->Cutaway;
    if (LastCut.size() != cut.size() || LastCutLevel != state.Level() || Blueprint->Width <= 0) return false;
    std::vector<int32_t> tiles;
    if (!Blueprint->WallComp->ChangedTiles((int8_t)state.Level(), LastCut, tiles)) return false;
    ColumnArea area;
    for (int32_t t : tiles) area.AddWall(state, *Blueprint, t % Blueprint->Width, t / Blueprint->Width, state.Level());
    area.Rects(out);
    return true;
}

// FIX(sims) SMOOTH: the areas of the tiles in Blueprint::ChangedTiles.
void World2D::TileDirtyRects(WorldState& state, std::vector<st::Rectangle>& floors, std::vector<st::Rectangle>& walls) {
    ColumnArea f, w;
    auto each = [&](const TileChange& t, int r, std::function<void(int, int)> add) {
        for (int y = std::max<int32_t>(0, t.Y - r); y <= std::min<int32_t>(Blueprint->Height - 1, t.Y + r); y++)
            for (int x = std::max<int32_t>(0, t.X - r); x <= std::min<int32_t>(Blueprint->Width - 1, t.X + r); x++) add(x, y);
    };
    for (auto& t : Blueprint->ChangedTiles) {
        if (t.Level > state.Level()) continue;
        if (t.Floor) each(t, t.Near ? 1 : 0, [&](int x, int y) { f.AddFloor(state, *Blueprint, x, y, t.Level); });
        // the corners and ends of the walls around it follow
        if (t.Wall) each(t, 1, [&](int x, int y) { w.AddWall(state, *Blueprint, x, y, t.Level); });
    }
    f.Rects(floors);
    w.Rects(walls);
}

st::Rectangle World2D::ObjectScreenBounds(ObjectComponent* obj, WorldState& state) {
    obj->ValidateSprite(state);
    auto b = obj->Bounding();
    if (b.Width <= 0 || b.Height <= 0) return st::Rectangle();
    auto oPx = state.WorldSpace.GetScreenFromTile(obj->DrawPosition());
    return st::Rectangle(b.X + (int32_t)oPx.X, b.Y + (int32_t)oPx.Y, b.Width, b.Height);
}

void World2D::TakeStaticBounds(WorldComponent* comp, std::vector<st::Rectangle>& dirty, bool& fallback) {
    auto it = StaticBounds.find(comp);
    if (it == StaticBounds.end()) return; // never painted in the static layer
    (void)fallback;
    if (it->second.Width > 0) dirty.push_back(it->second);
    StaticBounds.erase(it);
}

void World2D::Invalidate() {
    StaticFloor.Valid = StaticWall.Valid = StaticObjects.Valid = false;
    CompositeValid = false;
    HaveOrigin = false;
}

st::Vector2 World2D::GetScrollIncrement(const st::Vector2& pxOffset, WorldState& state) {
    auto scrollSize = SCROLL_BUFFER / state.PreciseZoom();
    return st::Vector2((float)std::floor(pxOffset.X / scrollSize) * scrollSize, (float)std::floor(pxOffset.Y / scrollSize) * scrollSize);
}

// The view [px, px + view) must stay inside [origin, origin + view + SCROLL_BUFFER): origin moves in steps of
// SCROLL_BUFFER/8 and keeps a margin on both sides.
st::Vector2 World2D::GetBufferOrigin(const st::Vector2& px) const {
    int32_t step = std::max<int32_t>(1, SCROLL_BUFFER / 8); // FIX(sims) SMOOTH: was / 4: thinner strips, more often
    int32_t m = (SCROLL_BUFFER - step) / 2;
    auto f = [&](float v) { return (float)((int32_t)std::floor(v / step) * step - m); };
    return st::Vector2(f(px.X), f(px.Y));
}

void World2D::RenderLayer(int layer, WorldState& state, const std::vector<st::Rectangle>* clips) {
    auto _2d = state._2D;
    auto& buf = LayerBuffer(layer);
    auto& fb = buf.Buffer;
    int32_t bw = Composite.Width, bh = Composite.Height;
    if (clips == nullptr) {
        if (layer == OBJECTS) StaticBounds.clear();
        fb.Resize(bw, bh);
        if (fb.Room.size() != fb.Color.size()) fb.EnableRoom(true);
        fb.Clear(0);
        fb.ResetClip();
        buf.Valid = true;
    } else for (auto& c : *clips) fb.ClearRect(c.X, c.Y, c.X + c.Width, c.Y + c.Height, 0);
    // what is drawn is collected for the box around all rects, then painted rect by rect
    auto clipAll = [&]() {
        if (clips == nullptr || clips->empty()) { fb.ResetClip(); return; }
        int32_t x0 = bw, y0 = bh, x1 = 0, y1 = 0;
        for (auto& c : *clips) { x0 = std::min(x0, c.X); y0 = std::min(y0, c.Y); x1 = std::max(x1, c.X + c.Width); y1 = std::max(y1, c.Y + c.Height); }
        fb.SetClip(x0, y0, x1, y1);
    };
    auto inAnyClip = [&](int32_t x, int32_t y, int32_t w, int32_t h) {
        for (auto& c : *clips) if (x < c.X + c.Width && y < c.Y + c.Height && x + w > c.X && y + h > c.Y) return true;
        return false;
    };
    auto direct = [&](std::function<void()> draw) { // the 3D meshes: straight into each rect
        if (clips == nullptr) { fb.ResetClip(); draw(); return; }
        for (auto& c : *clips) { fb.SetClip(c.X, c.Y, c.X + c.Width, c.Y + c.Height); draw(); }
        clipAll();
    };
    _2d->Target = &fb;
    _2d->SetScroll(Origin);
    clipAll();
    switch (layer) {
        case FLOOR:
            /** Draw archetecture to a texture **/
            if (Blueprint->Terrain) {
                // FSO_CPP: the terrain mesh (3D in FreeSims) is rasterized straight into the floor layer
                Blueprint->Terrain->DepthMode = _2d->OutputDepth;
                direct([&]() { Blueprint->Terrain->DrawInto(state, fb); });
            }
            _2d->Begin(state.Camera());
            Blueprint->FloorComp->Draw(state);
            _2d->End(clips);
            break;
        case WALL:
            _2d->Begin(state.Camera());
            Blueprint->WallComp->Draw(state);
            _2d->End(clips);
            // FSO_CPP: World3D drew the roof every frame when State.DrawRoofs; here it lives in the cached wall layer.
            if (state.DrawRoofs) direct([&]() { Blueprint->RoofComp.DrawInto(state, fb); });
            break;
        case OBJECTS: {
            /** Draw static objects to a texture **/
            _2d->Begin(state.Camera());
            for (auto obj : Blueprint->Objects) {
                if (obj->Level > state.Level()) continue;
                if (obj->renderInfo.Layer == WorldObjectRenderLayer::STATIC) {
                    auto tilePosition = obj->DrawPosition();
                    auto oPx = state.WorldSpace.GetScreenFromTile(tilePosition);
                    if (clips != nullptr) {
                        obj->ValidateSprite(state);
                        auto b = obj->Bounding();
                        if (!inAnyClip(b.X + (int32_t)oPx.X - (int32_t)Origin.X, b.Y + (int32_t)oPx.Y - (int32_t)Origin.Y, b.Width, b.Height)) continue;
                    }
                    _2d->OffsetPixel(oPx);
                    _2d->OffsetTile(tilePosition);
                    _2d->SetObjID(obj->ObjectID);
                    obj->Draw(state);
                    StaticBounds[obj] = ObjectScreenBounds(obj, state);
                }
            }
            _2d->End(clips);
            break;
        }
    }
    fb.ResetClip();
    _2d->Target = nullptr;
}

void World2D::ShiftBuffer(Framebuffer& fb, int32_t sx, int32_t sy) {
    // content moves by (sx, sy): new[x + sx, y + sy] = old[x, y]. FIX(sims) SMOOTH: nothing is copied (PixelPlane); the
    // pixels that wrap around the side land in the strip that is drawn next.
    ptrdiff_t by = (ptrdiff_t)sy * fb.Width + sx;
    fb.Color.Shift(by);
    fb.Depth.Shift(by);
    if (!fb.Room.empty()) fb.Room.Shift(by);
}

// drawSimpleRestoreDepth: copies a cached layer (colour + absolute depth) into dst with the depth test.
void World2D::MergeLayer(const Framebuffer& src, Framebuffer& dst, const st::Rectangle& rect) const {
    const uint16_t* rooms = src.Room.empty() ? nullptr : src.Room.data();
    int32_t x0 = std::max<int32_t>(0, rect.X), y0 = std::max<int32_t>(0, rect.Y);
    int32_t x1 = std::min(std::min(src.Width, dst.Width), rect.X + rect.Width), y1 = std::min(std::min(src.Height, dst.Height), rect.Y + rect.Height);
    for (int32_t y = y0; y < y1; y++) {
        const uint32_t* sc = &src.Color[(size_t)y * src.Width];
        const float* sd = &src.Depth[(size_t)y * src.Width];
        uint32_t* tc = &dst.Color[(size_t)y * dst.Width];
        float* td = &dst.Depth[(size_t)y * dst.Width];
        for (int32_t x = x0; x < x1; x++) {
            uint32_t c = sc[x];
            uint32_t a = c >> 24;
            if (a < 3) continue; // color.a < 0.01: discard
            float d = sd[x];
            if (d > td[x]) continue;
            td[x] = d;
            if (rooms) {
                // deferred ambient light (psZDepthSprite: colour * tex2D(ambientSampler, room))
                uint16_t room = rooms[(size_t)y * src.Width + x];
                if (room != 65535) {
                    const st::Color& l = (room == Framebuffer::OUTSIDE_LIGHT_ROOM) ? OutsideLight : AmbientLight[room];
                    uint32_t lr = l.R + (l.R >> 7), lg = l.G + (l.G >> 7), lb = l.B + (l.B >> 7), la = l.A + (l.A >> 7);
                    a = (a * la) >> 8;
                    c = (((c & 0xFF) * lr) >> 8) | (((((c >> 8) & 0xFF) * lg) >> 8) << 8) | (((((c >> 16) & 0xFF) * lb) >> 8) << 16) | (a << 24);
                }
            }
            if (a == 255) { tc[x] = c; continue; }
            uint32_t dc = tc[x], ia = 255 - a;
            uint32_t r = ((c & 0xFF) * a + (dc & 0xFF) * ia) / 255;
            uint32_t g = (((c >> 8) & 0xFF) * a + ((dc >> 8) & 0xFF) * ia) / 255;
            uint32_t b = (((c >> 16) & 0xFF) * a + ((dc >> 16) & 0xFF) * ia) / 255;
            uint32_t na = std::min<uint32_t>(255, a + ((dc >> 24) * ia) / 255);
            tc[x] = Framebuffer::Pack((uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)na);
        }
    }
}

void World2D::BuildComposite(const st::Rectangle& rect) {
    Composite.ClearRect(rect.X, rect.Y, rect.X + rect.Width, rect.Y + rect.Height, ClearColor);
    MergeLayer(StaticFloor.Buffer, Composite, rect);
    MergeLayer(StaticWall.Buffer, Composite, rect);
    MergeLayer(StaticObjects.Buffer, Composite, rect);
}

void World2D::Draw(WorldState& state, Framebuffer& target) {
    if (Blueprint == nullptr || !CompositeValid) { target.Clear(ClearColor); return; }
    auto _2d = state._2D;
    auto pxOffset = state.WorldSpace.GetScreenOffset();
    pxOffset = st::Vector2(-pxOffset.X, -pxOffset.Y);

    /**
     * Draw static layers: one row copy of the composite (the view is always inside it).
     */
    int32_t ox = (int32_t)(pxOffset.X - Origin.X), oy = (int32_t)(pxOffset.Y - Origin.Y);
    for (int32_t y = 0; y < target.Height; y++) {
        int32_t sy = y + oy;
        uint32_t* tc = &target.Color[(size_t)y * target.Width];
        float* td = &target.Depth[(size_t)y * target.Width];
        if (sy < 0 || sy >= Composite.Height) {
            std::fill(tc, tc + target.Width, ClearColor);
            std::fill(td, td + target.Width, std::numeric_limits<float>::infinity());
            continue;
        }
        int32_t x0 = std::max<int32_t>(0, -ox), x1 = std::min(target.Width, Composite.Width - ox);
        if (x0 > 0) { std::fill(tc, tc + x0, ClearColor); std::fill(td, td + x0, std::numeric_limits<float>::infinity()); }
        if (x1 < target.Width) { std::fill(tc + std::max<int32_t>(0, x1), tc + target.Width, ClearColor); std::fill(td + std::max<int32_t>(0, x1), td + target.Width, std::numeric_limits<float>::infinity()); }
        if (x1 > x0) {
            std::memcpy(tc + x0, &Composite.Color[(size_t)sy * Composite.Width + x0 + ox], (size_t)(x1 - x0) * sizeof(uint32_t));
            std::memcpy(td + x0, &Composite.Depth[(size_t)sy * Composite.Width + x0 + ox], (size_t)(x1 - x0) * sizeof(float));
        }
    }

    /**
     * Draw dynamic objects. If an object has been static for X frames move it back into the static layer
     */
    _2d->Target = &target;
    _2d->SetScroll(pxOffset);
    _2d->Begin(state.Camera());

    st::Rectangle worldBounds((int32_t)pxOffset.X, (int32_t)pxOffset.Y, (int32_t)state.WorldSpace.WorldPxWidth, (int32_t)state.WorldSpace.WorldPxHeight);

    for (auto obj : Blueprint->Objects) {
        if (obj->Level > state.Level()) continue;
        if (obj->renderInfo.Layer == WorldObjectRenderLayer::DYNAMIC) {
            auto tilePosition = obj->DrawPosition();
            auto oPx = state.WorldSpace.GetScreenFromTile(tilePosition);
            obj->ValidateSprite(state);
            auto b = obj->Bounding();
            st::Rectangle offBound(b.X + (int32_t)oPx.X, b.Y + (int32_t)oPx.Y, b.Width, b.Height);
            if (!(offBound.X < worldBounds.Right() && worldBounds.X < offBound.Right() &&
                  offBound.Y < worldBounds.Bottom() && worldBounds.Y < offBound.Bottom())) continue;
            _2d->OffsetPixel(oPx);
            _2d->OffsetTile(tilePosition);
            _2d->SetObjID(obj->ObjectID);
            obj->Draw(state);
        }
    }
    _2d->End();
    _2d->Target = nullptr;
}

}}
