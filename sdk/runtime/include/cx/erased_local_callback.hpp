// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/inline_object_slot.hpp>

namespace cx::rt {

// Finite local parser-like signature: exactly bool(int,int,Context&)
// invocation with nonthrowing actual targets. One concrete live target
// in the same already-proven inline lifetime storage; no heap, copied
// representation, arbitrary signature or std::function contract.
template<class Context> class erased_local_callback {
    static_assert(!is_reference<Context>::value, "callback requires a context object type");
    using storage_type = inline_slot_detail::storage;
    using invoke_fn = bool(*)(void*,int,int,Context&) noexcept;
    using transfer_fn = void*(*)(void*,storage_type&) noexcept;
    using destroy_fn = void(*)(void*) noexcept;

    storage_type storage_;
    void* object_;
    invoke_fn invoke_;
    transfer_fn transfer_;
    destroy_fn destroy_;

    template<class T>
    static bool call_target(void* object,int depth,int event,Context& context) noexcept {
        return (*static_cast<T*>(object))(depth,event,context);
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
        object_ = nullptr;
        invoke_ = nullptr;
        transfer_ = nullptr;
        destroy_ = nullptr;
    }

public:
    erased_local_callback() noexcept
        : object_(nullptr), invoke_(nullptr), transfer_(nullptr), destroy_(nullptr) {}
    erased_local_callback(const erased_local_callback&) = delete;
    erased_local_callback& operator=(const erased_local_callback&) = delete;
    erased_local_callback& operator=(erased_local_callback&&) = delete;
    ~erased_local_callback() noexcept { reset(); }

    erased_local_callback(erased_local_callback&& other) noexcept
        : object_(nullptr), invoke_(nullptr), transfer_(nullptr), destroy_(nullptr) {
        if (other.object_) {
            void* source = other.object_;
            invoke_fn call = other.invoke_;
            transfer_fn transfer = other.transfer_;
            destroy_fn destroy = other.destroy_;
            other.clear_metadata();
            // The actual typed transfer constructs the destination and
            // ends the old lifetime before publishing the new pointer.
            object_ = transfer(source,storage_);
            invoke_ = call;
            transfer_ = transfer;
            destroy_ = destroy;
        }
    }

    bool occupied() const noexcept { return object_ != nullptr; }

    template<class F>
    bool emplace(F&& target) noexcept {
        using T = remove_reference_t<F>;
        static_assert(!is_reference<F>::value && !is_const<T>::value,
                      "erased callback requires an explicit movable value");
        static_assert(inline_slot_detail::type_constraints<T>::validated);
        static_assert(is_same<decltype(cx::rt::declval<T&>()(cx::rt::declval<int&>(),
                       cx::rt::declval<int&>(),cx::rt::declval<Context&>())),bool>::value,
                      "erased callback target must return bool");
        static_assert(noexcept(cx::rt::declval<T&>()(cx::rt::declval<int&>(),
                       cx::rt::declval<int&>(),cx::rt::declval<Context&>())),
                      "erased callback target invocation must be nonthrowing");
        if (object_) return false;
        T* created = storage_.construct<T>(cx::rt::move(target));
        object_ = static_cast<void*>(created);
        invoke_ = &call_target<T>;
        transfer_ = &move_target<T>;
        destroy_ = &destroy_target<T>;
        return true;
    }

    bool try_invoke(bool& result,int depth,int event,Context& context) noexcept {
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
