// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cx/utility_core.hpp>

namespace cx::rt::inline_slot_detail {
struct placement_address { void* address; };
}

// Unique internal placement signature, no heap, no standard <new>
// forwarding or replacement of ordinary allocation. A slot supplies
// sufficient aligned caller-owned storage before using this overload.
inline void* operator new(std::size_t, cx::rt::inline_slot_detail::placement_address place) noexcept {
    return place.address;
}
inline void operator delete(void*, cx::rt::inline_slot_detail::placement_address) noexcept {}

namespace cx::rt {

namespace inline_slot_detail {

// Shared physical placement mechanism for actual lifetime owners.
// The untyped storage itself never claims there is a live object;
// the typed/erased owning caller retains and destroys the actual pointer.
template<class T> struct type_constraints {
    static_assert(!is_reference<T>::value, "inline slot requires an object type");
    static_assert(sizeof(T) <= 64, "inline slot object exceeds 64 bytes");
    static_assert(alignof(T) <= 16, "inline slot object alignment exceeds 16 bytes");
    static_assert(noexcept(T(cx::rt::declval<T&&>())), "inline slot requires a nonthrowing move");
    static_assert(noexcept(cx::rt::declval<T&>().~T()), "inline slot requires nonthrowing destruction");
    static constexpr bool validated = true;
};

class storage {
    alignas(16) unsigned char bytes_[64];
public:
    storage() noexcept {}
    storage(const storage&) = delete;
    storage& operator=(const storage&) = delete;
    storage(storage&&) = delete;
    storage& operator=(storage&&) = delete;

    template<class T, class... Args>
    T* construct(Args&&... args) noexcept {
        static_assert(type_constraints<T>::validated);
        static_assert(noexcept(T(cx::rt::declval<Args&&>()...)),
                      "inline slot requires nonthrowing construction");
        return ::new (placement_address{static_cast<void*>(bytes_)})
            T(cx::rt::forward<Args>(args)...);
    }

    template<class T>
    static void destroy(T* object) noexcept {
        object->~T();
    }
};

} // namespace inline_slot_detail

template<class T> class inline_object_slot {
    static_assert(inline_slot_detail::type_constraints<T>::validated);
    inline_slot_detail::storage storage_;
    T* active_;

public:
    inline_object_slot() noexcept : active_(nullptr) {}
    inline_object_slot(const inline_object_slot&) = delete;
    inline_object_slot& operator=(const inline_object_slot&) = delete;
    inline_object_slot(inline_object_slot&&) = delete;
    inline_object_slot& operator=(inline_object_slot&&) = delete;
    ~inline_object_slot() noexcept { reset(); }

    bool occupied() const noexcept { return active_ != nullptr; }
    // A borrowed pointer is valid only while the existing object is
    // live in this slot. After reset or transfer, reacquire via get().
    T* get() noexcept { return active_; }
    const T* get() const noexcept { return active_; }

    template<class... Args>
    bool emplace(Args&&... args) noexcept {
        if (active_) return false;
        T* object = storage_.construct<T>(cx::rt::forward<Args>(args)...);
        active_ = object;
        return true;
    }

    void reset() noexcept {
        if (active_) {
            T* object = active_;
            active_ = nullptr;
            inline_slot_detail::storage::destroy(object);
        }
    }

    // Destructive transfer to a vacant slot, never copy raw bytes.
    // The exact constructed destination pointer is retained; the source
    // object is explicitly destroyed and its slot becomes vacant.
    bool transfer_from(inline_object_slot& source) noexcept {
        if (this == &source || active_ || !source.active_) return false;
        T* object = storage_.construct<T>(cx::rt::move(*source.active_));
        active_ = object;
        source.reset();
        return true;
    }
};

} // namespace cx::rt
