/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// FSO.SimAntics.Engine.VMStackFrame
#include "simantics/engine/VMStackFrame.h"
#include "simantics/engine/VMThread.h"
#include "simantics/entities/VMEntity.h"
#include "simantics/VMContext.h"
namespace FSO { namespace SimAntics { namespace Engine {
namespace {
const size_t kSpare = 64; // the depth of all scripts together that is reached often
struct SpareFrames {
    std::vector<void*> Blocks;                // of one size: a frame with its shared_ptr counters
    std::vector<std::vector<int16_t>> Lists;  // Args and Locals
    SpareFrames() { Blocks.reserve(kSpare); Lists.reserve(kSpare * 2); }
};
SpareFrames& Spare() { static SpareFrames* spare = new SpareFrames(); return *spare; } // never destroyed: frames can end at exit

template <class T> struct FrameAllocator {
    using value_type = T;
    FrameAllocator() = default;
    template <class U> FrameAllocator(const FrameAllocator<U>&) {}
    T* allocate(size_t n) {
        auto& blocks = Spare().Blocks;
        if (n == 1 && !blocks.empty()) { void* p = blocks.back(); blocks.pop_back(); return (T*)p; }
        return (T*)::operator new(n * sizeof(T));
    }
    void deallocate(T* p, size_t n) {
        auto& blocks = Spare().Blocks;
        if (n == 1 && blocks.size() < kSpare) blocks.push_back(p);
        else ::operator delete(p);
    }
    template <class U> bool operator==(const FrameAllocator<U>&) const { return true; }
    template <class U> bool operator!=(const FrameAllocator<U>&) const { return false; }
};
}

// (allocate_shared asks the allocator for one type only, so all blocks have one size)
std::shared_ptr<VMStackFrame> VMStackFrame::Make() {
    auto frame = std::allocate_shared<VMStackFrame>(FrameAllocator<VMStackFrame>());
    auto& lists = Spare().Lists;
    for (auto* list : { &frame->Args, &frame->Locals })
        if (!lists.empty()) { list->swap(lists.back()); lists.pop_back(); }
    return frame;
}

VMStackFrame::~VMStackFrame() {
    auto& lists = Spare().Lists;
    for (auto* list : { &Args, &Locals })
        if (list->capacity() > 0 && list->capacity() <= 64 && lists.size() < kSpare * 2) { list->clear(); lists.push_back(std::move(*list)); }
}

FSO::Content::GameObjectResource* VMStackFrame::CallerPrivate() const { return Caller->Object->Resource; }
FSO::Content::GameObjectResource* VMStackFrame::CalleePrivate() const { return Callee->Object->Resource; }
FSO::Content::GameObjectResource* VMStackFrame::StackObjPrivate() const { return StackObject->Object->Resource; }
FSO::Content::GameGlobal* VMStackFrame::Global() const { return Thread->Context->Globals; }
FSO::SimAntics::VM* VMStackFrame::VM() const { return Thread->Context->VM; }
// TS1(sims): see StackObjectRawID.
int16_t VMStackFrame::StackObjectID() const { return (StackObject != nullptr) ? StackObject->ObjectID : StackObjectRawID; }
}}}
