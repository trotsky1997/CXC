// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/indirect.hpp requires a freestanding target"
#endif

#include <memory>
#include <type_traits>
#include <utility>

namespace std {

// Owning, nullable value wrapper using the freestanding std::allocator.
template<class T>
class indirect {
    static_assert(is_object_v<T> && !is_array_v<T> && is_same_v<T, remove_cv_t<T>>,
                  "std::indirect requires an unqualified non-array object type");

    T* ptr_ = nullptr;
    using node_allocator = allocator<T>;
    using traits = allocator_traits<node_allocator>;

    template<class... Args>
    constexpr void construct(Args&&... args) {
        node_allocator alloc;
        T* fresh = traits::allocate(alloc, 1);
        struct allocation_guard {
            node_allocator& allocator;
            T* pointer;
            constexpr ~allocation_guard() { if (pointer) traits::deallocate(allocator, pointer, 1); }
        } guard{alloc, fresh};
        traits::construct(alloc, fresh, std::forward<Args>(args)...);
        ptr_ = fresh;
        guard.pointer = nullptr;
    }

    constexpr void destroy() noexcept {
        if (ptr_) {
            node_allocator alloc;
            traits::destroy(alloc, ptr_);
            traits::deallocate(alloc, ptr_, 1);
            ptr_ = nullptr;
        }
    }

public:
    using value_type = T;
    using allocator_type = node_allocator;
    using allocator_type_public = allocator_type;
    constexpr allocator_type get_allocator() const noexcept { return {}; }
    constexpr bool valueless_after_move() const noexcept { return ptr_ == nullptr; }

    constexpr indirect() requires is_default_constructible_v<T> { construct(); }
    constexpr indirect() requires (!is_default_constructible_v<T>) = delete;

    template<class... Args>
        requires is_constructible_v<T, Args...>
    constexpr explicit indirect(in_place_t, Args&&... args) {
        construct(std::forward<Args>(args)...);
    }

    constexpr indirect(const indirect& other) requires is_copy_constructible_v<T> {
        if (other.ptr_) construct(*other.ptr_);
    }
    constexpr indirect(const indirect&) requires (!is_copy_constructible_v<T>) = delete;

    constexpr indirect(indirect&& other) noexcept : ptr_(exchange(other.ptr_, nullptr)) {}

    constexpr ~indirect() { destroy(); }

    constexpr indirect& operator=(const indirect& other) requires is_copy_constructible_v<T> {
        if (this != addressof(other)) {
            indirect staged(other);
            swap(staged);
        }
        return *this;
    }
    constexpr indirect& operator=(const indirect&) requires (!is_copy_constructible_v<T>) = delete;

    constexpr indirect& operator=(indirect&& other) noexcept {
        if (this != addressof(other)) {
            destroy();
            ptr_ = exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    template<class U = T>
        requires is_constructible_v<T, U&&> && is_assignable_v<T&, U&&>
    constexpr indirect& operator=(U&& value) {
        if (ptr_) {
            *ptr_ = std::forward<U>(value);
        } else {
            construct(std::forward<U>(value));
        }
        return *this;
    }

    constexpr T* get() noexcept { return ptr_; }
    constexpr const T* get() const noexcept { return ptr_; }
    constexpr T& operator*() noexcept { if (!ptr_) __builtin_trap(); return *ptr_; }
    constexpr const T& operator*() const noexcept { if (!ptr_) __builtin_trap(); return *ptr_; }
    constexpr T* operator->() noexcept { if (!ptr_) __builtin_trap(); return ptr_; }
    constexpr const T* operator->() const noexcept { if (!ptr_) __builtin_trap(); return ptr_; }
    constexpr explicit operator bool() const noexcept { return ptr_ != nullptr; }

    constexpr void reset() noexcept { destroy(); }
    template<class... Args>
        requires is_constructible_v<T, Args...>
    constexpr void emplace(Args&&... args) {
        indirect staged(in_place, std::forward<Args>(args)...);
        swap(staged);
    }

    constexpr void swap(indirect& other) noexcept { std::swap(ptr_, other.ptr_); }
    friend constexpr void swap(indirect& a, indirect& b) noexcept { a.swap(b); }
};

} // namespace std
