// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <cx/inline_object_slot.hpp>

namespace cx::rt {
namespace copyable_callback_detail {

// The actual vendor parser passes an enum event with uint8_t
// representation. This bounded precursor never turns it into int.
template<class Event, bool = __is_enum(Event)> struct valid_event : false_type {};
template<class Event> struct valid_event<Event,true>
    : is_same<__underlying_type(Event),std::uint8_t> {};

}

// The concrete bounded copyable local callback precursor. Unlike full
// std::function this requires an actually const-callable, nonthrowing
// target with a nonthrowing copy in the finite inline storage.
template<class Event, class Context> class copyable_enum_callback {
    static_assert(copyable_callback_detail::valid_event<Event>::value,
                  "copyable callback requires an underlying uint8_t enum event");
    static_assert(!is_reference<Context>::value, "callback requires a context object");
    using storage_type = inline_slot_detail::storage;
    using invoke_fn = bool(*)(const void*,int,Event,Context&) noexcept;
    using copy_fn = void*(*)(const void*,storage_type&) noexcept;
    using transfer_fn = void*(*)(void*,storage_type&) noexcept;
    using destroy_fn = void(*)(void*) noexcept;

    storage_type storage_;
    void* object_;
    invoke_fn invoke_;
    copy_fn copy_;
    transfer_fn transfer_;
    destroy_fn destroy_;

    template<class T>
    static bool call_target(const void* object,int depth,Event event,Context& context) noexcept {
        return (*static_cast<const T*>(object))(depth,event,context);
    }
    template<class T>
    static void* copy_target(const void* object,storage_type& destination) noexcept {
        const T* source = static_cast<const T*>(object);
        return static_cast<void*>(destination.construct<T>(*source));
    }
    template<class T>
    static void* move_target(void* object,storage_type& destination) noexcept {
        T* source = static_cast<T*>(object);
        T* result = destination.construct<T>(cx::rt::move(*source));
        storage_type::destroy(source);
        return static_cast<void*>(result);
    }
    template<class T>
    static void destroy_target(void* object) noexcept {
        storage_type::destroy(static_cast<T*>(object));
    }

    void clear_metadata() noexcept {
        object_ = nullptr; invoke_ = nullptr; copy_ = nullptr;
        transfer_ = nullptr; destroy_ = nullptr;
    }

public:
    copyable_enum_callback() noexcept
        : object_(nullptr), invoke_(nullptr), copy_(nullptr), transfer_(nullptr), destroy_(nullptr) {}
    copyable_enum_callback(decltype(nullptr)) noexcept : copyable_enum_callback() {}
    copyable_enum_callback& operator=(const copyable_enum_callback&) = delete;
    copyable_enum_callback& operator=(copyable_enum_callback&&) = delete;
    ~copyable_enum_callback() noexcept { reset(); }

    copyable_enum_callback(const copyable_enum_callback& other) noexcept
        : copyable_enum_callback() {
        try_copy_from(other);
    }

    copyable_enum_callback(copyable_enum_callback&& other) noexcept
        : copyable_enum_callback() {
        if (other.object_) {
            void* source = other.object_;
            invoke_fn call = other.invoke_;
            copy_fn copy = other.copy_;
            transfer_fn transfer = other.transfer_;
            destroy_fn destroy = other.destroy_;
            other.clear_metadata();
            object_ = transfer(source,storage_);
            invoke_ = call; copy_ = copy; transfer_ = transfer; destroy_ = destroy;
        }
    }

    explicit operator bool() const noexcept { return object_ != nullptr; }

    // Explicit copy into vacant storage only. An occupied destination,
    // empty source or self-copy is refused without modifying either.
    bool try_copy_from(const copyable_enum_callback& source) noexcept {
        if (this == &source || object_ || !source.object_) return false;
        object_ = source.copy_(source.object_,storage_);
        invoke_ = source.invoke_;
        copy_ = source.copy_;
        transfer_ = source.transfer_;
        destroy_ = source.destroy_;
        return true;
    }

    template<class F>
    bool emplace(F&& target) noexcept {
        using T = remove_reference_t<F>;
        static_assert(!is_reference<F>::value && !is_const<T>::value,
                      "copyable callback requires an explicit movable value");
        static_assert(inline_slot_detail::type_constraints<T>::validated);
        static_assert(noexcept(T(cx::rt::declval<const T&>())),
                      "copyable callback requires a nonthrowing copy");
        static_assert(is_same<decltype(cx::rt::declval<const T&>()(cx::rt::declval<int&>(),
                       cx::rt::declval<Event&>(),cx::rt::declval<Context&>())),bool>::value,
                      "copyable callback target must return bool from a const invocation");
        static_assert(noexcept(cx::rt::declval<const T&>()(cx::rt::declval<int&>(),
                       cx::rt::declval<Event&>(),cx::rt::declval<Context&>())),
                      "copyable callback target invocation must be nonthrowing");
        if (object_) return false;
        T* created = storage_.construct<T>(cx::rt::move(target));
        object_ = static_cast<void*>(created);
        invoke_ = &call_target<T>;
        copy_ = &copy_target<T>;
        transfer_ = &move_target<T>;
        destroy_ = &destroy_target<T>;
        return true;
    }

    bool try_invoke(bool& result,int depth,Event event,Context& context) const noexcept {
        if (!object_) return false;
        const bool value = invoke_(object_,depth,event,context);
        result = value;
        return true;
    }

    void reset() noexcept {
        if (object_) {
            void* object = object_;
            destroy_fn destroy = destroy_;
            clear_metadata();
            destroy(object);
        }
    }
};

} // namespace cx::rt
