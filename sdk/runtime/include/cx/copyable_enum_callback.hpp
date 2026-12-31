// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include "inline_object_slot.hpp"

namespace cx::rt {
namespace copyable_callback_detail {

// The actual vendor parser passes an enum event with uint8_t
// representation. This bounded precursor never turns it into int.
template<class Event, bool = __is_enum(Event)> struct valid_event : false_type {};
template<class Event> struct valid_event<Event,true>
    : is_same<__underlying_type(Event),std::uint8_t> {};

// One actual lifetime owner shared between the selected invokers.
// Each invoker checks its own exact signature before publishing a target.
template<class Invoke> class owner {
    using invoke_fn=Invoke;
    using storage_type = inline_slot_detail::storage;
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

protected:
    const void* object() const noexcept {return object_;}
    invoke_fn invoker() const noexcept {return invoke_;}

    template<class T,class F>
    bool construct_target(F&& target,invoke_fn invoke) noexcept {
        static_assert(inline_slot_detail::type_constraints<T>::validated);
        static_assert(noexcept(T(cx::rt::declval<const T&>())),
                      "copyable callback requires a nonthrowing copy");
        if (object_) return false;
        T* created = storage_.construct<T>(cx::rt::forward<F>(target));
        object_ = static_cast<void*>(created);
        invoke_ = invoke;
        copy_ = &copy_target<T>;
        transfer_ = &move_target<T>;
        destroy_ = &destroy_target<T>;
        return true;
    }

public:
    owner() noexcept
        : object_(nullptr), invoke_(nullptr), copy_(nullptr), transfer_(nullptr), destroy_(nullptr) {}
    owner(decltype(nullptr)) noexcept : owner() {}
    owner& operator=(const owner&) = delete;
    owner& operator=(owner&&) = delete;
    ~owner() noexcept { reset(); }

    owner(const owner& other) noexcept
        : owner() {
        try_copy_from(other);
    }

    owner(owner&& other) noexcept
        : owner() {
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
    bool try_copy_from(const owner& source) noexcept {
        if (this == &source || object_ || !source.object_) return false;
        object_ = source.copy_(source.object_,storage_);
        invoke_ = source.invoke_;
        copy_ = source.copy_;
        transfer_ = source.transfer_;
        destroy_ = source.destroy_;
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

}

// The concrete bounded copyable local callback precursor. Unlike full
// std::function this requires an actually const-callable target with
// a nonthrowing copy in finite inline storage. Default invocation is
// nonthrowing; the explicit throwing variant changes only invocation.
template<class Event, class Context, bool RequireNoexcept = true> class copyable_enum_callback
    : private copyable_callback_detail::owner<bool(*)(const void*,int,Event,Context&) noexcept(RequireNoexcept)> {
    static_assert(copyable_callback_detail::valid_event<Event>::value,
                  "copyable callback requires an underlying uint8_t enum event");
    static_assert(!is_reference<Context>::value, "callback requires a context object");

    using Base=copyable_callback_detail::owner<bool(*)(const void*,int,Event,Context&) noexcept(RequireNoexcept)>;
    template<class T>
    static bool call_target(const void* object,int depth,Event event,Context& context) noexcept(RequireNoexcept) {
        return (*static_cast<const T*>(object))(depth,event,context);
    }

    template<class T,class F>
    bool construct_target(F&& target) noexcept {
        static_assert(is_same<decltype(cx::rt::declval<const T&>()(cx::rt::declval<int&>(),
                       cx::rt::declval<Event&>(),cx::rt::declval<Context&>())),bool>::value,
                      "copyable callback target must return bool from a const invocation");
        static_assert(!RequireNoexcept || noexcept(cx::rt::declval<const T&>()(cx::rt::declval<int&>(),
                       cx::rt::declval<Event&>(),cx::rt::declval<Context&>())),
                      "copyable callback target invocation must be nonthrowing");
        return Base::template construct_target<T>(cx::rt::forward<F>(target),&call_target<T>);
    }
public:
    copyable_enum_callback() noexcept = default;
    copyable_enum_callback(decltype(nullptr)) noexcept {}
    copyable_enum_callback(const copyable_enum_callback&) noexcept = default;
    copyable_enum_callback(copyable_enum_callback&&) noexcept = default;
    copyable_enum_callback& operator=(const copyable_enum_callback&) = delete;
    copyable_enum_callback& operator=(copyable_enum_callback&&) = delete;
    explicit operator bool() const noexcept {return this->object()!=nullptr;}
    void reset() noexcept {Base::reset();}
    bool try_copy_from(const copyable_enum_callback& other) noexcept {return Base::try_copy_from(other);}

    // Existing explicit movable-value entry; no accidental borrowed owner.
    template<class F>
    bool emplace(F&& target) noexcept {
        using T = remove_reference_t<F>;
        static_assert(!is_reference<F>::value && !is_const<T>::value,
                      "copyable callback requires an explicit movable value");
        return construct_target<T>(cx::rt::forward<F>(target));
    }

    // Real parser APIs may receive an lvalue callback. Construct the owned
    // target in-place directly from that live const lvalue, exactly once.
    template<class T>
    bool emplace_copy(const T& target) noexcept {
        return construct_target<T>(target);
    }

    // Assign the result only after the actual invocation returns. A throwing
    // target propagates its exception without changing callback ownership
    // or this output. The Context's own already-performed effects remain.
    bool try_invoke(bool& result,int depth,Event event,Context& context) const noexcept(RequireNoexcept) {
        if (!this->object()) return false;
        const bool value = this->invoker()(this->object(),depth,event,context);
        result = value;
        return true;
    }

};

// Explicit finite parser-like throwing invocation, not a generic
// std::function facade. All owned target lifetime operations remain noexcept.
template<class Event,class Context>
using copyable_throwing_enum_callback = copyable_enum_callback<Event,Context,false>;

} // namespace cx::rt
