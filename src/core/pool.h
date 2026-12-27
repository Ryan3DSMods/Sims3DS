// sims — a memory block of its own for pictures, sounds, clothes and animations (big, short-lived, can be read again).
// FIX(sims) memory: mixed with the thousands of small, lasting pieces of a lot (objects, scripts) they left the heap in
// small holes: on the regular 3DS a 60 KB sound failed with 9 MB free. Without Init (tools, PC) this is plain malloc.
#pragma once
#include <cstddef>
#include <new>
#include <vector>

namespace st { namespace pool {

/// Reserves the block; once, before the first use. False when there is no memory for it (then malloc is used).
bool Init(size_t bytes);
void* Alloc(size_t bytes);  // from the block, else malloc, else nullptr
void Free(void* p);
bool Active();
size_t Size();
size_t FreeBytes();
size_t Largest();           // the largest piece that fits now
bool Check();               // tests: the block's lists are sound

template <class T> struct Allocator {
    using value_type = T;
    Allocator() = default;
    template <class U> Allocator(const Allocator<U>&) {}
    T* allocate(size_t n) { void* p = Alloc(n * sizeof(T)); if (p == nullptr) throw std::bad_alloc(); return (T*)p; }
    void deallocate(T* p, size_t) { Free(p); }
    template <class U> bool operator==(const Allocator<U>&) const { return true; }
    template <class U> bool operator!=(const Allocator<U>&) const { return false; }
};
}
template <class T> using pool_vector = std::vector<T, pool::Allocator<T>>;
}
