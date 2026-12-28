/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// FSO.SimAntics.VM
#include "simantics/VM.h"
#include "hit/HITSound.h"
#include "simantics/VMContext.h"
#include "simantics/VMAI.h"
#include "simantics/entities/VMEntity.h"
#include "simantics/entities/VMAvatar.h"
#include "simantics/entities/VMGameObject.h"
#include "simantics/entities/VMMultitileGroup.h"
#include "simantics/engine/VMThread.h"
#include "simantics/engine/VMTS1Travel.h"
#include "simantics/engine/translator/VMTranslator.h"
#include "simantics/model/TSOPlatform/VMTSOLotState.h"
#include "content/ContentManager.h"
#include <algorithm>
#include <stdexcept>

namespace FSO { namespace SimAntics {
using namespace FSO::SimAntics::Model;
using FSO::Files::Formats::IFF::Chunks::BHAV;

static bool _UseWorld = true;
bool VM::UseWorld() { return _UseWorld; }
void VM::UseWorld(bool value) {
    _UseWorld = value;
    VMContext::UseWorld = value;
    VMEntity::UseWorld = value;
}

TSOPlatform::VMTSOLotState* VM::TSOState() const {
    return (PlatformState != nullptr && PlatformState->IsTSOLotState()) ? (TSOPlatform::VMTSOLotState*)PlatformState.get() : nullptr;
}

std::unordered_map<BHAV*, std::unique_ptr<VMRoutine>>& VM::_Assembled() {
    static std::unordered_map<BHAV*, std::unique_ptr<VMRoutine>> map;
    return map;
}
std::vector<VM*>& VM::LiveVMs() { // subscribers of the static OnBHAVChange event
    static std::vector<VM*> list;
    return list;
}

VM::VM(VMContext* context, VMHeadlineRendererProvider* headline) {
    context->VM = this;
    this->Context = context;
    Headline = headline;
    TuningCache.reset(new VMTuningCache());
    FreeWill.reset(new VMFreeWill(this));
    LiveVMs().push_back(this); // OnBHAVChange += VM_OnBHAVChange;
}

VM::~VM() {
    auto& l = LiveVMs();
    l.erase(std::remove(l.begin(), l.end(), this), l.end());
    for (auto& e : EntityStore) e->Thread.reset(); // threads reference entities; drop them first
}

VMEntity* VM::OwnEntity(VMEntity* entity) {
    EntityStore.emplace_back(entity);
    return entity;
}
Entities::VMMultitileGroup* VM::OwnGroup(Entities::VMMultitileGroup* group) {
    GroupStore.emplace_back(group);
    return group;
}

/// Gets an entity from this VM.
VMEntity* VM::GetObjectById(int16_t id) {
    // FIX(sims) speed: scripts ask this for almost every instruction that touches another object
    return (uint16_t)id < IdTable.size() ? IdTable[(uint16_t)id] : nullptr;
}

void VM::SetById(int16_t id, VMEntity* entity) {
    if (entity != nullptr) {
        ObjectsById[id] = entity;
        if ((uint16_t)id >= IdTable.size()) IdTable.resize((size_t)(uint16_t)id + 64, nullptr);
        IdTable[(uint16_t)id] = entity;
    } else {
        ObjectsById.erase(id);
        if ((uint16_t)id < IdTable.size()) IdTable[(uint16_t)id] = nullptr;
    }
}

VMEntity* VM::GetObjectByPersist(uint32_t id) {
    for (auto x : Entities) if (x->PersistID == id) return x;
    return nullptr;
}

/// Initializes this Virtual Machine.
void VM::Init() {
    Context->Globals = FSO::Content::Content::Get()->WorldObjectGlobals->Get("global", false);
    PlatformState = std::make_shared<TSOPlatform::VMTSOLotState>();
    PlatformState->ActivateValidator(this);
    GlobalState.assign(38, 0); // FIX(sims): FreeSO `new short[38]` (TS1 globals 0-37)
    GlobalState[20] = 255; //Game Edition. Basically, what "expansion packs" are running. Let's just say all of them.
    GlobalState[25] = 4; //as seen in EA-Land edith's simulator globals, this needs to be set for people to do their idle interactions.
    GlobalState[17] = 4; //Runtime Code Version, is this in EA-Land.
    // STUB(3ds): if (Driver is VMServerDriver) EODHost = new VMEODHost();
}

void VM::Reset() {
    std::vector<VMEntity*> avatars;
    for (auto x : Entities) if (FSO::SimAntics::ToAvatar(x) != nullptr && x->PersistID > 65535) avatars.push_back(x);
    //TODO: all avatars with persist ID are not npcs in TSO. right now though everything has a persist ID...
    for (auto avatar : avatars) avatar->Delete(true, Context);

    auto ents = Entities;
    for (auto ent : ents) {
        if (ent->Thread != nullptr) {
            if (ent->Thread->BlockingState != nullptr) ent->Thread->BlockingState = nullptr;
            if (ent->Thread->EODConnection != nullptr) ent->Thread->EODConnection = nullptr;
        }
        if (ent->Object->OBJ->GUID == 0x3929AADC) ent->Delete(true, Context);
    }
    //foreach (var ent in ents) ent.Reset(Context); duplicates dogs apparently?? tf
}

void VM::UpdateTuning() {
    TuningCache->UpdateTuning(this);
}

void VM::Update() {
    if (LastFrameSpeed != SpeedMultiplier) {
        // C# collected the sounds of SoundEntities, a set FreeSims never fills (so its pause never happened).
        // TS1(sims): every entity's sounds: TVs, radios and loops pause with the game, as in The Sims.
        std::vector<std::shared_ptr<FSO::HIT::HITSound>> allSounds;
        for (auto ent : Entities) {
            for (auto& x : ent->SoundThreads) if (x.Sound != nullptr) allSounds.push_back(x.Sound);
        }

        if (SpeedMultiplier < 1 && LastFrameSpeed >= 1) for (auto& x : allSounds) x->Pause();
        else if (SpeedMultiplier >= 1 && LastFrameSpeed < 1) for (auto& x : allSounds) x->Resume();
        LastFrameSpeed = SpeedMultiplier;
    }

    if (!Ready || AlternateTick) {
        Tick();
    } else {
        //fractional animation for avatars
        for (auto obj : Entities) {
            auto ava = FSO::SimAntics::ToAvatar(obj);
            if (ava != nullptr) ava->FractionalAnim(0.5f);
        }
    }
    AlternateTick = !AlternateTick;
}

void VM::Tick() {
    if (BHAVDirty) {
        for (auto ent : Entities) if (ent->Thread != nullptr) ent->Thread->RoutineDirty = true;
        BHAVDirty = false;
    }

    //Tick for the Free Will control
    // TS1(sims): FreeSims' random visitor "free will" is not TS1 behaviour (FreeSO removed it): TS1 Sims and
    // visitors choose through their own main trees ('try autonomy' -> Find Best Interaction).
    if (Context->Blueprint != nullptr && !TS1)
        FreeWill->Tick(this);

    // STUB(3ds): C# ran `Driver.Tick(this)` (VMNetDriver: local/client/server) which applied queued net
    // commands and then called InternalTick. Single player on 3DS: tick directly.
    InternalTick();
    Ready = true;
}

void VM::InternalTick() {
    // STUB(3ds): GlobalLink.Tick / EODHost.Tick — no TSO server.
    Context->Clock->Tick();
    GlobalState[6] = (int16_t)Context->Clock->Seconds();
    GlobalState[5] = (int16_t)Context->Clock->Minutes;
    GlobalState[0] = (int16_t)Context->Clock->Hours;
    // TS1(sims): FreeSO GetGlobalValue reads Day of Month / Month / Year (globals 1, 7, 8) from the clock.
    GlobalState[1] = (int16_t)Context->Clock->DayOfMonth;
    GlobalState[7] = (int16_t)Context->Clock->Month;
    GlobalState[8] = (int16_t)Context->Clock->Year;
    GlobalState[4] = (int16_t)Context->Clock->TimeOfDay();

    Context->Architecture()->Tick();

    auto entCpy = Entities;
    for (auto obj : entCpy) {
        Context->StepRandom(); // C#: NextRandom(1)
        obj->Tick(); //run object specific tick behaviors, like lockout count decrement
    }
    if (TS1) Engine::Utils::VMTS1Travel::KeepSelectedSim(this); // FIX(sims) H1: global 3 names a living Sim
    //Context.SetToNextCache.VerifyPositions(); use only for debug!
}

/// Adds an entity to this Virtual Machine.
void VM::AddEntity(VMEntity* entity) {
    // TS1(sims): a saved object being restored takes its saved id (see PendingIDsByGUID).
    bool pending = false;
    if (!PendingIDsByGUID.empty() && entity->Object != nullptr && entity->Object->OBJ != nullptr) {
        auto pit = PendingIDsByGUID.find(entity->Object->OBJ->GUID);
        if (pit != PendingIDsByGUID.end() && pit->second > 0 && ObjectsById.find(pit->second) == ObjectsById.end()) {
            entity->ObjectID = pit->second;
            ReservedObjectIDs.erase(pit->second);
            PendingIDsByGUID.erase(pit);
            pending = true;
        }
    }
    if (!pending) {
        if (ObjectsById.find(ObjectId) != ObjectsById.end() || ReservedObjectIDs.count(ObjectId)) ObjectId = NextObjID();
        entity->ObjectID = ObjectId;
    }
    SetById(entity->ObjectID, entity);
    AddToObjList(this->Entities, entity);
    if (!entity->GhostImage) Context->SetToNextCache->NewObject(entity);
    ObjectId = NextObjID();
}

void VM::AddToObjList(std::vector<VMEntity*>& list, VMEntity* entity) {
    if (list.size() == 0) { list.push_back(entity); return; }
    int id = entity->ObjectID - 1;
    int max = (int)list.size() - 1;
    int min = 0;
    while (max - 1 > min) {
        int mid = (max + min) / 2;
        int nid = list[mid]->ObjectID;
        if (id < nid) max = mid;
        else min = mid;
    }
    int index = (list[min]->ObjectID > id) ? min : ((list[max]->ObjectID > id) ? max : max + 1);
    list.insert(list.begin() + index, entity);
}

/// Removes an entity from this Virtual Machine.
void VM::RemoveEntity(VMEntity* entity) {
    auto it = std::find(Entities.begin(), Entities.end(), entity);
    if (it != Entities.end()) {
        Context->SetToNextCache->RemoveObject(entity);
        Entities.erase(it);
        SetById(entity->ObjectID, nullptr);
        if (entity->ObjectID < ObjectId) ObjectId = entity->ObjectID; //this id is now the smallest free object id.
    }
    if (!entity->Dead && FSO::SimAntics::ToAvatar(entity) != nullptr) Departed.emplace_back(entity, Context->Clock->Ticks);
    entity->Dead = true;
}

void VM::SweepDeparted() { // FIX(sims) memory: see VM.h
    int64_t now = Context->Clock->Ticks;
    for (size_t i = 0; i < Departed.size();) {
        if (now - Departed[i].second < 3000) { i++; continue; }
        auto av = FSO::SimAntics::ToAvatar(Departed[i].first);
        if (av != nullptr && av->Avatar) av->Avatar->ReleaseBody();
        Departed[i] = Departed.back();
        Departed.pop_back();
    }
}

void VM::NoteRemoved(VMEntity* entity) {
    if (entity->Sweep != VMEntity::SweepState::InUse) return;
    entity->Sweep = VMEntity::SweepState::Removed;
    Removed.emplace_back(entity, Context->Clock->Ticks);
}

void VM::SweepRemoved(const std::vector<VMEntity*>& held) { // FIX(sims) memory: see VM.h
    using State = VMEntity::SweepState;
    const int64_t MinAge = 3000, Every = 600; // ticks
    const int Enough = 16;                    // a sweep looks at every entity: wait until it is worth it
    int64_t now = Context->Clock->Ticks;
    if (now - SweptAt < Every) return;
    int old = 0;
    for (auto& r : Removed) {
        r.first->Sweep = State::Removed; // (a sweep that ran out of memory leaves its marks behind)
        if (now - r.second >= MinAge) old++;
    }
    if (old < Enough) return;
    SweptAt = now;

    std::vector<VMEntity*> refs, reached;
    auto reach = [&](VMEntity* e) {
        if (e == nullptr || e->Sweep != State::Removed) return;
        e->Sweep = State::Reached;
        reached.push_back(e);
    };
    auto reachRefs = [&]() { for (auto e : refs) reach(e); refs.clear(); };
    // the world refers to components, not to entities
    std::vector<std::pair<const void*, VMEntity*>> parts;
    for (auto& r : Removed) if (r.first->WorldUI) parts.emplace_back(r.first->WorldUI.get(), r.first);
    std::sort(parts.begin(), parts.end());
    auto reachPart = [&](const void* part) {
        if (part == nullptr) return;
        auto it = std::lower_bound(parts.begin(), parts.end(), std::make_pair(part, (VMEntity*)nullptr));
        if (it != parts.end() && it->first == part) reach(it->second);
    };
    auto visit = [&](VMEntity* e) {
        reach(e->Container);
        for (auto c : e->Contained) reach(c);
        if (e->AsAvatar() != nullptr) reach(e->GetSlot(0)); // what a Sim carries
        if (e->MultitileGroup != nullptr) for (auto o : e->MultitileGroup->Objects) reach(o);
        if (e->GhostOriginal != nullptr) for (auto o : e->GhostOriginal->Objects) reach(o);
        if (e->Headline) { reach(e->Headline->Target); reach(e->Headline->IconTarget); }
        if (e->WorldUI) reachPart(e->WorldUI->Container);
        if (e->Thread) { e->Thread->References(refs); reachRefs(); }
    };

    // what is in use: the lot, the caches, the world, the caller, and what was removed only just now
    for (auto e : Entities) reach(e);
    for (auto e : held) reach(e);
    for (auto e : SoundEntities) reach(e);
    for (auto& r : Removed) if (now - r.second < MinAge) reach(r.first);
    for (auto& room : Context->RoomInfo) for (auto e : room.Entities) reach(e);
    if (Context->SetToNextCache) Context->SetToNextCache->References(refs);
    if (Context->ObjectQueries) {
        Context->ObjectQueries->References(refs);
        for (auto& g : Context->ObjectQueries->MultitileByPersist)
            if (g.second != nullptr) refs.insert(refs.end(), g.second->Objects.begin(), g.second->Objects.end());
    }
    if (FreeWill) {
        refs.insert(refs.end(), FreeWill->Objects.begin(), FreeWill->Objects.end());
        refs.insert(refs.end(), FreeWill->Entities.begin(), FreeWill->Entities.end());
        refs.insert(refs.end(), FreeWill->Visitors.begin(), FreeWill->Visitors.end());
        refs.push_back(FreeWill->Target);
        refs.push_back(FreeWill->Subject);
    }
    reachRefs();
    if (auto bp = Context->Blueprint) {
        for (auto c : bp->Objects) reachPart(c);
        for (auto c : bp->Avatars) reachPart(c);
        for (auto& d : bp->Damage) reachPart(d.Component);
    }
    if (Context->World != nullptr) reachPart(Context->World->State.ScrollAnchor);
    for (auto& e : EntityStore) if (e->Sweep == State::InUse) visit(e.get());
    while (!reached.empty()) { auto e = reached.back(); reached.pop_back(); visit(e); }

    // what was not reached goes: out of the lists, then the threads (as in ~VM), the entities, and the groups nobody is in
    std::vector<std::unique_ptr<VMEntity>> dead;
    dead.reserve(old); // from here on nothing may throw
    size_t kept = 0;
    for (size_t i = 0; i < EntityStore.size(); i++) {
        if (EntityStore[i]->Sweep == State::Removed) { dead.push_back(std::move(EntityStore[i])); continue; }
        if (kept != i) EntityStore[kept] = std::move(EntityStore[i]);
        kept++;
    }
    EntityStore.resize(kept);
    auto isDead = [](const std::pair<VMEntity*, int64_t>& r) { return r.first->Sweep == State::Removed; };
    Departed.erase(std::remove_if(Departed.begin(), Departed.end(), isDead), Departed.end());
    Removed.erase(std::remove_if(Removed.begin(), Removed.end(), isDead), Removed.end());
    for (auto& r : Removed) { // still in use: look at it again after a while
        r.first->Sweep = State::Removed;
        if (now - r.second >= MinAge) r.second = now;
    }
    if (dead.empty()) return;
    for (auto& e : dead) e->Thread.reset();
    dead.clear();
    for (auto& g : GroupStore) g->Kept = false;
    auto keep = [](Entities::VMMultitileGroup* g) { if (g != nullptr) g->Kept = true; };
    for (auto& e : EntityStore) { keep(e->MultitileGroup); keep(e->GhostOriginal); }
    if (Context->ObjectQueries) for (auto& g : Context->ObjectQueries->MultitileByPersist) keep(g.second);
    GroupStore.erase(std::remove_if(GroupStore.begin(), GroupStore.end(),
                                    [](const std::unique_ptr<Entities::VMMultitileGroup>& g) { return !g->Kept; }), GroupStore.end());
}

void VM::DeleteFromObjList(std::vector<VMEntity*>& list, VMEntity* entity) {
    if (list.size() == 0) { return; }
    int id = entity->ObjectID;
    int max = (int)list.size();
    int min = 0;
    while (max > min) {
        int mid = (max + min) / 2;
        int nid = list[mid]->ObjectID;
        if (id < nid) max = mid;
        else if (id == nid) {
            list.erase(list.begin() + mid); //found it
            return;
        }
        else min = mid + 1;
    }
    //list.RemoveAt(min);
}

/// Finds the next free object ID and remembers it for use when making another object.
int16_t VM::NextObjID() {
    for (int16_t i = ObjectId; i > 0; i++)
        if (ObjectsById.find(i) == ObjectsById.end() && ReservedObjectIDs.count(i) == 0) return i; // TS1(sims): reserved ids
    return 0;
}

int16_t VM::GetGlobalValue(uint16_t var) {
    // should this be in VMContext?
    // FIX(sims): FreeSO bounds globals by the array (TS1 has 38: Behavior.iff STR#129, 33 "Machine Level" ..
    // 37 "Filter Flags for Transit Screen" are read by the expansion packs' controllers). FreeSims capped at 32.
    if (var >= GlobalState.size()) throw std::runtime_error("Global Access out of bounds!");
    return GlobalState[var];
}

bool VM::SetGlobalValue(uint16_t var, int16_t value) {
    if (var >= GlobalState.size()) throw std::runtime_error("Global Access out of bounds!"); // FIX(sims): see Get
    GlobalState[var] = value;
    return true;
}

static uint32_t g_AssembledGen = 1; // see Assemble

VMRoutine* VM::Assemble(BHAV* bhav) {
    // FIX(sims) speed: the answer is kept with the tree, valid until a routine is released (every call of a tree asks)
    if (bhav->RuntimeGen == g_AssembledGen) return static_cast<VMRoutine*>(bhav->RuntimeRoutine);
    auto& assembled = _Assembled();
    auto it = assembled.find(bhav);
    VMRoutine* result;
    if (it != assembled.end()) result = it->second.get();
    else {
        auto routine = Engine::VMTranslator::Assemble(this, bhav);
        result = routine.get();
        assembled[bhav] = std::move(routine);
    }
    bhav->RuntimeRoutine = result;
    bhav->RuntimeGen = g_AssembledGen;
    return result;
}

bool VM::ReleaseAssembled() { // TS1(sims): see VM.h
    if (!LiveVMs().empty()) return false;
    auto& assembled = _Assembled();
    g_AssembledGen++;
    assembled.clear();
    std::unordered_map<BHAV*, std::unique_ptr<VMRoutine>>().swap(assembled);
    return true;
}

void VM::BHAVChanged(BHAV* bhav) {
    bhav->RuntimeVer++;
    g_AssembledGen++;
    // NOTE: C# drops the cached routine; frames may still point at it, so we keep the old one alive
    // by leaking it into a graveyard instead of freeing it.
    static std::vector<std::unique_ptr<VMRoutine>> graveyard;
    auto& assembled = _Assembled();
    auto it = assembled.find(bhav);
    if (it != assembled.end()) { graveyard.push_back(std::move(it->second)); assembled.erase(it); }
    for (auto vm : LiveVMs()) vm->VM_OnBHAVChange();
}

void VM::SignalDialog(VMDialogInfo& info) {
    if (OnDialog) OnDialog(info);
}

std::unique_ptr<VMSandboxRestoreState> VM::Sandbox() {
    std::unique_ptr<VMSandboxRestoreState> state(new VMSandboxRestoreState());
    state->Entities = Entities;
    state->ObjectId = ObjectId;
    state->ObjectsById = ObjectsById;
    state->SetToNext = std::move(Context->SetToNextCache);

    Context->SetToNextCache.reset(new VMSetToNextCache(Context));
    Entities.clear();
    ObjectsById.clear();
    IdTable.clear();
    ObjectId = 1;

    return state;
}

void VM::SandboxRestore(std::unique_ptr<VMSandboxRestoreState> state) {
    Entities = state->Entities;
    ObjectsById = state->ObjectsById;
    IdTable.clear();
    for (auto& o : state->ObjectsById) SetById(o.first, o.second);
    ObjectId = state->ObjectId;
    Context->SetToNextCache = std::move(state->SetToNext);
}

void VM::BreakpointHit(VMEntity* entity) {
    if (!OnBreakpoint) entity->Thread->ThreadBreak = Engine::VMThreadBreakMode::Active; //no handler..
    else OnBreakpoint(entity);
}

}}
