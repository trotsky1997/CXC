// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native allocator requires -ffreestanding"
#endif
#include <cstddef>
#include <cx/native_exception_base.hpp>
#include <cx/utility_core.hpp>
#include <cx/inline_object_slot.hpp>

// Actual selected strong scalar allocation ABI. No incomplete <new>
// facade: these declarations match the selected provider directly.
void* operator new(std::size_t);
void operator delete(void*) noexcept;

// Actual raw-pointer allocator subset. Incomplete element type aliases do
// not require its layout; allocate/construct require complete supported
// storage and the real selected typed-failure allocation provider. No
// arbitrary allocator policy, fancy pointer, over-alignment or Strict claim.
namespace cx::rt::native_allocator_detail {
template<class T> constexpr std::size_t maximum_count() noexcept {
    static_assert(is_same<T,remove_cv_t<T>>::value,"allocator requires cv-unqualified element");
    static_assert(alignof(T)<=16,"selected allocator supports alignment up to 16");
    return static_cast<std::size_t>(-1)/sizeof(T);
}
template<class T,class... Args>
T* construct(T* destination,Args&&... args) {
    static_assert(is_same<T,remove_cv_t<T>>::value,"allocator construct requires cv-unqualified element");
    static_assert(alignof(T)<=16,"selected allocator supports alignment up to 16");
    return ::new (inline_slot_detail::placement_address{static_cast<void*>(destination)})
        T(cx::rt::forward<Args>(args)...);
}
}

namespace std {
#if __cplusplus >= 202002L
template<class T,class... Args>
constexpr T* construct_at(T* destination,Args&&... args) {
    return cx::rt::native_allocator_detail::construct<T>(destination,cx::rt::forward<Args>(args)...);
}
#endif
#if __cplusplus >= 201703L
template<class T>
constexpr void destroy_at(T* value) {
#if __cplusplus >= 202002L
    if constexpr (__is_array(T)) {
        for (auto& element : *value) std::destroy_at(__builtin_addressof(element));
    } else
#endif
        value->~T();
}
#endif
template<class T> class allocator {
    static_assert(cx::rt::is_same<T,cx::rt::remove_cv_t<T>>::value,
                  "allocator requires cv-unqualified element");
    static_assert(!cx::rt::is_reference<T>::value,"allocator requires object element");
    static_assert(!cx::rt::is_same<T,void>::value,"allocator requires nonvoid element");
public:
    using value_type=T;
    using pointer=T*;
    using const_pointer=const T*;
    using size_type=size_t;
    using difference_type=ptrdiff_t;
    using propagate_on_container_move_assignment=cx::rt::true_type;
    using is_always_equal=cx::rt::true_type;
    template<class U> struct rebind { using other=allocator<U>; };

    constexpr allocator() noexcept=default;
    template<class U> constexpr allocator(const allocator<U>&) noexcept {}
    // Real length check precedes multiplication. The actual selected
    // operator new checks its additional allocation extent and maps a
    // failed allocation to its real typed bad_alloc.
    [[nodiscard]] T* allocate(size_type count) {
        if (count>cx::rt::native_allocator_detail::maximum_count<T>()) {
#if defined(__cpp_exceptions)
            throw bad_array_new_length();
#else
            __builtin_trap();
#endif
        }
        return static_cast<T*>(::operator new(count*sizeof(T)));
    }
    void deallocate(T* memory,size_type) noexcept {
        ::operator delete(static_cast<void*>(memory));
    }
};
template<class T,class U>
constexpr bool operator==(const allocator<T>&,const allocator<U>&) noexcept { return true; }
template<class T,class U>
constexpr bool operator!=(const allocator<T>&,const allocator<U>&) noexcept { return false; }

template<class Alloc> struct allocator_traits;
template<class T> struct allocator_traits<allocator<T>> {
    using allocator_type=allocator<T>;
    using value_type=T;
    using pointer=T*;
    using const_pointer=const T*;
    using void_pointer=void*;
    using const_void_pointer=const void*;
    using difference_type=ptrdiff_t;
    using size_type=size_t;
    using propagate_on_container_copy_assignment=cx::rt::false_type;
    using propagate_on_container_move_assignment=cx::rt::true_type;
    using propagate_on_container_swap=cx::rt::false_type;
    using is_always_equal=cx::rt::true_type;
    template<class U> using rebind_alloc=allocator<U>;
    template<class U> using rebind_traits=allocator_traits<allocator<U>>;
    [[nodiscard]] static pointer allocate(allocator_type& a,size_type n) { return a.allocate(n); }
    static void deallocate(allocator_type& a,pointer p,size_type n) noexcept { a.deallocate(p,n); }
    static constexpr size_type max_size(const allocator_type&) noexcept {
        return cx::rt::native_allocator_detail::maximum_count<T>();
    }
    static allocator_type select_on_container_copy_construction(const allocator_type& a) noexcept {
        return a;
    }
    // The caller owns actual raw storage throughout construction and
    // deallocates it if construction throws. Never destroy an object
    // whose lifetime did not start.
    template<class U,class... Args>
    static void construct(allocator_type&,U* p,Args&&... args) {
        (void)cx::rt::native_allocator_detail::construct<U>(p,cx::rt::forward<Args>(args)...);
    }
    template<class U>
    static void destroy(allocator_type&,U* p) noexcept(noexcept(p->~U())) { p->~U(); }
};
} // namespace std
