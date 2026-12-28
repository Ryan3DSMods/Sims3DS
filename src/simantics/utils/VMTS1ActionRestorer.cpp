/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// ADDED(sims) issue #14 — see VMTS1ActionRestorer.h
#include "simantics/utils/VMTS1ActionRestorer.h"
#include "simantics/VM.h"
#include "simantics/VMContext.h"
#include "simantics/engine/VMQueuedAction.h"
#include "simantics/engine/VMStackFrame.h"
#include "simantics/engine/VMSuitProvider.h"
#include "simantics/engine/VMThread.h"
#include "simantics/entities/VMAvatar.h"
#include "simantics/entities/VMGameObject.h"
#include "simantics/model/VMMotive.h"
#include "simantics/model/VMPersonDataVariable.h"
#include "simantics/model/VMStackObjectVariable.h"
#include "content/ContentManager.h"
#include "files/formats/iff/IffFile.h"
#include "files/formats/iff/chunks/BHAV.h"
#include "files/formats/iff/chunks/OBJD.h"
#include "files/formats/iff/chunks/OBJM.h"
#include "files/formats/iff/chunks/OBJT.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace FSO { namespace SimAntics { namespace Utils {

using namespace FSO::Files::Formats::IFF::Chunks;
using namespace FSO::SimAntics::Engine;
using namespace FSO::SimAntics::Model;

namespace {

/// The saved icon: the other Sim of a social, whose own object has no picture.
void RestoreIcon(FSO::SimAntics::VM* vm, VMQueuedAction& action, const OBJMInteraction& rec) {
    auto icon = rec.Icon != 0 ? vm->GetObjectById(rec.Icon) : nullptr;
    if (icon != nullptr && !icon->Dead && !icon->GhostImage) action.IconOwner(icon);
}

/// The queue entry for a saved interaction, when the object still offers it to this Sim.
std::shared_ptr<VMQueuedAction> Rebuild(FSO::SimAntics::VM* vm, VMAvatar* ava, const OBJMInteraction& rec) {
    if (rec.TTAIndex < 0 || rec.TargetID == 0 || (rec.Flags & (int32_t)OBJMInteractionFlags::UserInterrupted)) return nullptr;
    auto target = vm->GetObjectById(rec.TargetID);
    if (target == nullptr || target->Dead || target->GhostImage) return nullptr;
    // half of what two Sims (or pets) did together on their own: the other half is gone
    bool user = (rec.Flags & (int32_t)OBJMInteractionFlags::UserInitiated) != 0;
    if (!user && FSO::SimAntics::ToAvatar(target) != nullptr) return nullptr;
    bool offered = false;
    for (auto& item : target->GetPieMenu(vm, ava, false)) if ((int32_t)item.ID == rec.TTAIndex && item.Param0 == rec.Args[0]) { offered = true; break; }
    if (!offered) return nullptr;
    std::vector<int16_t> args = { rec.Args[0], 0, 0, 0 };
    auto action = target->GetAction(rec.TTAIndex, ava, vm->Context, &args);
    if (action == nullptr || action->ActionRoutine == nullptr) return nullptr;
    action->Priority = (int16_t)(user ? VMQueuePriority::UserDriven : VMQueuePriority::Autonomous);
    action->UserQueued = user;
    RestoreIcon(vm, *action, rec);
    return action;
}

/// A sleeping Sim: the whole script state. False (and nothing changed) when any part of it does not check out.
bool Resume(FSO::SimAntics::VM* vm, VMAvatar* ava, const OBJMInstance& inst, int32_t containerID, int32_t containerSlot, const std::map<uint16_t, uint32_t>& types) {
    auto& person = inst.PersonData;
    auto& act = person.ActiveInteraction;
    auto container = vm->GetObjectById((int16_t)containerID);
    auto target = vm->GetObjectById(act.TargetID);
    if (container == nullptr || container->Dead || target == nullptr || target->Dead || !act.IsValid() || inst.Stack.size() < 2) return false;
    auto action = target->GetAction(act.TTAIndex, ava, vm->Context);
    if (action == nullptr || action->ActionRoutine == nullptr || (int16_t)action->ActionRoutine->ID != act.ActionTreeID) return false;

    auto content = FSO::Content::Content::Get();
    std::vector<std::shared_ptr<VMStackFrame>> frames;
    int entry = -1;
    for (size_t i = 0; i < inst.Stack.size(); i++) {
        auto& sf = inst.Stack[i];
        auto type = types.find((uint16_t)sf.CodeOwnerObjType);
        auto owner = type == types.end() ? nullptr : content->WorldObjects->Get(type->second, true);
        if (owner == nullptr || owner->Resource == nullptr) return false;
        BHAV* tree = nullptr;
        if (sf.TreeID < 4096) tree = vm->Context->Globals->Resource->Get<BHAV>((uint16_t)sf.TreeID);
        else if (sf.TreeID < 8192) tree = owner->Resource->Get<BHAV>((uint16_t)sf.TreeID);
        else if (owner->Resource->SemiGlobal != nullptr) tree = owner->Resource->SemiGlobal->Get<BHAV>((uint16_t)sf.TreeID);
        auto routine = tree ? vm->Assemble(tree) : nullptr;
        if (routine == nullptr || sf.NodeID < 0 || sf.NodeID >= (int)routine->Instructions.size()) return false;
        auto f = std::make_shared<VMStackFrame>();
        f->Thread = ava->Thread.get();
        f->Routine = routine;
        f->InstructionPointer = (uint16_t)sf.NodeID;
        f->Caller = f->Callee = ava;
        f->CodeOwner = owner;
        f->StackObject = vm->GetObjectById(sf.StackObjectID);
        f->StackObjectRawID = sf.StackObjectID;
        f->Args = sf.Parameters;
        if (f->Args.size() < 4) f->Args.resize(4, 0);
        f->Locals = sf.Locals;
        if (f->Locals.size() < (size_t)routine->Locals) f->Locals.resize((size_t)routine->Locals, 0);
        if (entry < 0 && routine == action->ActionRoutine) { entry = (int)i; f->SpecialResult = VMSpecialResult::Interaction; }
        f->ActionTree = entry >= 0;
        frames.push_back(f);
    }
    if (entry < 1) return false; // the interaction runs on top of the Sim's main tree
    // whose code runs: from each use record's stack depth on, its object
    for (auto& use : person.ObjectUses) {
        auto obj = vm->GetObjectById(use.TargetID);
        if (obj == nullptr) return false;
        for (size_t i = (size_t)std::max<int32_t>(0, use.StackLength - 1); i < frames.size(); i++) frames[i]->Callee = obj;
    }
    if (frames[(size_t)entry]->Callee != target) return false;
    if (ava->Container != container && !container->PlaceInSlot(ava, containerSlot, true, vm->Context)) return false;

    // lying the way they lay (the slot leaves the Sim facing as before)
    if (inst.ObjectData.size() > (size_t)VMStackObjectVariable::Direction)
        ava->Direction((FSO::LotView::Model::Direction)(1 << (inst.ObjectData[(size_t)VMStackObjectVariable::Direction] & 7)));

    auto thread = ava->Thread.get();
    thread->Stack = frames;
    action->Priority = (int16_t)act.Priority;
    action->UserQueued = (act.Flags & (int32_t)OBJMInteractionFlags::UserInitiated) != 0;
    RestoreIcon(vm, *action, act);
    thread->Queue.clear();
    thread->Queue.push_back(action);
    thread->ActiveQueueBlock = 0;
    thread->BlockingState = nullptr;
    thread->QueueDirty = true;
    for (size_t i = 0; i < inst.TempRegisters.size() && i < thread->TempRegisters.size(); i++) thread->TempRegisters[i] = inst.TempRegisters[i];

    static const VMPersonDataVariable running[] = { VMPersonDataVariable::Posture, VMPersonDataVariable::CurrentOutfit, VMPersonDataVariable::Priority, VMPersonDataVariable::NonInterruptable };
    for (auto v : running) if ((size_t)v < person.PersonData.size()) ava->SetPersonData(v, person.PersonData[(size_t)v]);
    auto suit = VMSuitProvider::GetPersonSuitTS1(ava, (uint16_t)ava->GetPersonData(VMPersonDataVariable::CurrentOutfit));
    if (!suit.IsNull() && suit.Type == VMSuitResult::Kind::OutfitID) ava->BodyOutfit(suit.OutfitID);
    ava->SetMotiveData(VMMotive::SleepState, (int16_t)std::lround(person.MotiveData[(size_t)VMMotive::SleepState]));
    ava->ClearMotiveChanges();
    for (auto& d : person.MotiveDeltas)
        if (d.Motive >= 0 && d.Motive < 16) ava->SetMotiveChange((VMMotive)d.Motive, (int16_t)std::lround(d.TickDelta * 1800.0f), (int16_t)std::lround(d.StopAt));
    return true;
}

}

int VMTS1ActionRestorer::Restore(FSO::Files::Formats::IFF::IffFile* house, const std::vector<VMAvatar*>& family) {
    if (house == nullptr) return 0;
    auto objms = house->List<OBJM>();
    auto objts = house->List<OBJT>();
    if (objms.empty() || objts.empty() || !objms[0]->Decoded) return 0;
    std::map<uint16_t, uint32_t> types;
    for (auto& e : objts[0]->Entries) types[(uint16_t)e.TypeID] = e.GUID;
    int count = 0;
    char buf[256];
    for (auto ava : family) {
        if (ava == nullptr || ava->Dead || ava->Thread == nullptr || !ava->Thread->Queue.empty()) continue;
        auto it = objms[0]->ObjectData.find(ava->ObjectID);
        if (it == objms[0]->ObjectData.end() || it->second.GUID != ava->Object->OBJ->GUID || !it->second.Instance || !it->second.Instance->HasPersonData) continue;
        auto& inst = *it->second.Instance;
        auto& person = inst.PersonData;
        if (ava->Position() == FSO::LotView::Model::LotTilePos::OUT_OF_WORLD || (inst.X == -16 && inst.Y == -16)) continue; // at work, at school
        bool asleep = std::lround(person.MotiveData[(size_t)VMMotive::SleepState]) != 0 && it->second.ContainerID != 0;
        bool resumed = asleep && Resume(VM, ava, inst, it->second.ContainerID, it->second.ContainerSlot, types);
        std::string names = resumed ? "goes on with " + ava->Thread->Queue[0]->Name : std::string();
        std::vector<const OBJMInteraction*> list;
        if (!resumed) list.push_back(&person.ActiveInteraction);
        for (auto& q : person.InteractionQueue) list.push_back(&q);
        for (auto rec : list) {
            auto action = Rebuild(VM, ava, *rec);
            if (action == nullptr) continue;
            // the saved order, behind what is there (EnqueueAction would sort an autonomous first action to the end)
            ava->Thread->EnqueueAction(action);
            auto& q = ava->Thread->Queue;
            auto at = std::find(q.begin(), q.end(), action);
            if (at != q.end() && at + 1 != q.end()) { q.erase(at); q.push_back(action); }
            names += (names.empty() ? "queued again: " : ", ") + action->Name;
        }
        if (names.empty()) continue;
        ava->Thread->QueueDirty = true;
        count++;
        snprintf(buf, sizeof buf, "%s %s", ava->ToString().c_str(), names.c_str());
        Log.push_back(buf);
    }
    return count;
}

}}}
