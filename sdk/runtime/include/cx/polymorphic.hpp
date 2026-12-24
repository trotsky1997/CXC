// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/polymorphic.hpp requires a freestanding target"
#endif

#include <memory>
#include <type_traits>
#include <utility>

namespace cx {

// Allocator-aware owning value with a type-erased, copyable dynamic type.
// Allocators must use raw pointers. An empty state is possible after a move
// or reset. Access through * or -> requires a nonempty value.
template<class T, class Allocator = std::allocator<T>>
class polymorphic {
    static_assert(std::is_object_v<T> && !std::is_array_v<T> &&
                  std::is_same_v<T, std::remove_cv_t<T>>);
    using traits = std::allocator_traits<Allocator>;
    static_assert(std::is_same_v<typename traits::value_type, T>);

    struct erased {
        T* value;
        erased* (*clone)(const erased*, const Allocator&);
        void (*dispose)(erased*, const Allocator&) noexcept;
    };

    template<class U>
    struct node : erased {
        U object;

        template<class... Args>
        explicit node(Args&&... args)
            : erased{nullptr, &copy_node<U>, &delete_node<U>},
              object(std::forward<Args>(args)...) {
            this->value = static_cast<T*>(std::addressof(object));
        }
    };

    template<class U>
    using node_allocator = typename traits::template rebind_alloc<node<U>>;

    template<class U, class... Args>
    static erased* make_node(const Allocator& alloc, Args&&... args) {
        using A = node_allocator<U>;
        using N = std::allocator_traits<A>;
        static_assert(std::is_same_v<typename N::pointer, node<U>*>);
        A a(alloc);
        auto* p = N::allocate(a, 1);
        struct guard {
            A& alloc;
            node<U>* ptr;
            ~guard() { if (ptr) N::deallocate(alloc, ptr, 1); }
        } rollback{a, p};
        N::construct(a, p, std::forward<Args>(args)...);
        rollback.ptr = nullptr;
        return p;
    }

    template<class U>
    static erased* copy_node(const erased* p, const Allocator& alloc) {
        return make_node<U>(alloc, static_cast<const node<U>*>(p)->object);
    }

    template<class U>
    static void delete_node(erased* p, const Allocator& alloc) noexcept {
        using A = node_allocator<U>;
        using N = std::allocator_traits<A>;
        A a(alloc);
        auto* n = static_cast<node<U>*>(p);
        N::destroy(a, n);
        N::deallocate(a, n, 1);
    }

    [[no_unique_address]] Allocator alloc_;
    erased* ptr_ = nullptr;

    static bool compatible(const Allocator& a, const Allocator& b) {
        if constexpr (traits::is_always_equal::value) return true;
        else return a == b;
    }

    void clear() noexcept {
        auto* p = std::exchange(ptr_, nullptr);
        if (p) p->dispose(p, alloc_);
    }

    static erased* copy_of(const polymorphic& other, const Allocator& alloc) {
        return other.ptr_ ? other.ptr_->clone(other.ptr_, alloc) : nullptr;
    }

    template<class U>
    static constexpr bool valid_type = std::is_convertible_v<U*, T*> &&
        std::is_same_v<U, std::remove_cv_t<U>> && !std::is_abstract_v<U> &&
        std::is_copy_constructible_v<U>;

public:
    using value_type = T;
    using allocator_type = Allocator;

    polymorphic() requires std::is_default_constructible_v<T>
        : polymorphic(std::allocator_arg, Allocator{}, std::in_place_type<T>) {}

    explicit polymorphic(std::allocator_arg_t, const Allocator& a)
        requires std::is_default_constructible_v<T>
        : polymorphic(std::allocator_arg, a, std::in_place_type<T>) {}

    template<class U>
        requires (!std::is_same_v<std::remove_cvref_t<U>, polymorphic> &&
                  valid_type<std::remove_cvref_t<U>> &&
                  std::is_constructible_v<std::remove_cvref_t<U>, U&&>)
    explicit polymorphic(U&& value)
        : polymorphic(std::allocator_arg, Allocator{},
                      std::in_place_type<std::remove_cvref_t<U>>, std::forward<U>(value)) {}

    template<class U>
        requires (!std::is_same_v<std::remove_cvref_t<U>, polymorphic> &&
                  valid_type<std::remove_cvref_t<U>> &&
                  std::is_constructible_v<std::remove_cvref_t<U>, U&&>)
    polymorphic(std::allocator_arg_t, const Allocator& a, U&& value)
        : polymorphic(std::allocator_arg, a, std::in_place_type<std::remove_cvref_t<U>>,
                      std::forward<U>(value)) {}

    template<class U, class... Args>
        requires (valid_type<U> && std::is_constructible_v<U, Args...>)
    explicit polymorphic(std::in_place_type_t<U>, Args&&... args)
        : polymorphic(std::allocator_arg, Allocator{}, std::in_place_type<U>,
                      std::forward<Args>(args)...) {}

    template<class U, class... Args>
        requires (valid_type<U> && std::is_constructible_v<U, Args...>)
    polymorphic(std::allocator_arg_t, const Allocator& a, std::in_place_type_t<U>, Args&&... args)
        : alloc_(a), ptr_(make_node<U>(alloc_, std::forward<Args>(args)...)) {}

    polymorphic(const polymorphic& other)
        : alloc_(traits::select_on_container_copy_construction(other.alloc_)),
          ptr_(copy_of(other, alloc_)) {}

    polymorphic(std::allocator_arg_t, const Allocator& a, const polymorphic& other)
        : alloc_(a), ptr_(copy_of(other, alloc_)) {}

    polymorphic(polymorphic&& other) noexcept(std::is_nothrow_move_constructible_v<Allocator>)
        : alloc_(std::move(other.alloc_)), ptr_(std::exchange(other.ptr_, nullptr)) {}

    polymorphic(std::allocator_arg_t, const Allocator& a, polymorphic&& other)
        : alloc_(a) {
        if (compatible(alloc_, other.alloc_)) ptr_ = std::exchange(other.ptr_, nullptr);
        else {
            ptr_ = copy_of(other, alloc_);
            other.clear();
        }
    }

    ~polymorphic() { clear(); }

    polymorphic& operator=(const polymorphic& other) {
        if (this == std::addressof(other)) return *this;
        if constexpr (traits::propagate_on_container_copy_assignment::value) {
            // Clone with the new allocator before releasing the old allocation.
            polymorphic staged(std::allocator_arg, other.alloc_, other);
            clear();
            alloc_ = other.alloc_;
            ptr_ = std::exchange(staged.ptr_, nullptr);
        } else {
            polymorphic staged(std::allocator_arg, alloc_, other);
            std::swap(ptr_, staged.ptr_);
        }
        return *this;
    }

    polymorphic& operator=(polymorphic&& other)
        noexcept(traits::propagate_on_container_move_assignment::value
                 ? std::is_nothrow_move_assignable_v<Allocator>
                 : traits::is_always_equal::value) {
        if (this == std::addressof(other)) return *this;
        if constexpr (traits::propagate_on_container_move_assignment::value) {
            clear();
            alloc_ = std::move(other.alloc_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        } else if (compatible(alloc_, other.alloc_)) {
            clear();
            ptr_ = std::exchange(other.ptr_, nullptr);
        } else {
            polymorphic staged(std::allocator_arg, alloc_, other);
            std::swap(ptr_, staged.ptr_);
            other.clear();
        }
        return *this;
    }

    allocator_type get_allocator() const { return alloc_; }
    bool valueless_after_move() const noexcept { return !ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }
    T* get() noexcept { return ptr_ ? ptr_->value : nullptr; }
    const T* get() const noexcept { return ptr_ ? ptr_->value : nullptr; }
    T& operator*() noexcept { if (!ptr_) __builtin_trap(); return *ptr_->value; }
    const T& operator*() const noexcept { if (!ptr_) __builtin_trap(); return *ptr_->value; }
    T* operator->() noexcept { if (!ptr_) __builtin_trap(); return ptr_->value; }
    const T* operator->() const noexcept { if (!ptr_) __builtin_trap(); return ptr_->value; }

    void reset() noexcept { clear(); }

    template<class U, class... Args>
        requires (valid_type<U> && std::is_constructible_v<U, Args...>)
    void emplace(Args&&... args) {
        auto* fresh = make_node<U>(alloc_, std::forward<Args>(args)...);
        clear();
        ptr_ = fresh;
    }

    void swap(polymorphic& other)
        noexcept(traits::propagate_on_container_swap::value
                 ? std::is_nothrow_swappable_v<Allocator>
                 : traits::is_always_equal::value) {
        if (this == std::addressof(other)) return;
        if constexpr (traits::propagate_on_container_swap::value) {
            using std::swap;
            swap(alloc_, other.alloc_);
            swap(ptr_, other.ptr_);
        } else if (compatible(alloc_, other.alloc_)) {
            std::swap(ptr_, other.ptr_);
        } else {
            // Each allocation remains paired with its original allocator.
            polymorphic left(std::allocator_arg, alloc_, other);
            polymorphic right(std::allocator_arg, other.alloc_, *this);
            std::swap(ptr_, left.ptr_);
            std::swap(other.ptr_, right.ptr_);
        }
    }

    friend void swap(polymorphic& a, polymorphic& b) noexcept(noexcept(a.swap(b))) {
        a.swap(b);
    }
};

} // namespace cx
