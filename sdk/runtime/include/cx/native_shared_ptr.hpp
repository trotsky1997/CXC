// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native strong owner requires -ffreestanding"
#endif
#include <cx/native_allocator.hpp>
#include "native_shared_count.hpp"

// Deliberately strong-only selected make_shared ownership. This header
// is not added to the public selected <memory> closure until actual
// concurrent distinct owners and typed lifetime have passed.
namespace cx::rt::native_shared_detail {
template<class> struct array_type : cx::rt::false_type {};
template<class T,std::size_t N> struct array_type<T[N]> : cx::rt::true_type {};
template<class T> struct array_type<T[]> : cx::rt::true_type {};
template<class To> void accepts_pointer(To*) noexcept;
template<class To,class From>
using implicit_pointer = decltype(accepts_pointer<To>(cx::rt::declval<From*>()));

struct control {
    strong_count strong;
    void (*dispose)(control*) noexcept;
    explicit control(void (*action)(control*) noexcept) noexcept : strong(),dispose(action) {}
};

// A single actual typed allocation owns both the control and the concrete
// object. The concrete pointer returned by placement is retained; base
// shared handles retain a separately adjusted view pointer.
template<class T> struct block : control {
    static_assert(!array_type<T>::value && !cx::rt::is_reference<T>::value,
                  "selected make_shared requires a concrete nonarray object");
    static_assert(cx::rt::is_same<T,cx::rt::remove_cv_t<T>>::value);
    static_assert(alignof(T)<=16,"selected make_shared supports alignment up to 16");
    static_assert(noexcept(cx::rt::declval<T&>().~T()),
                  "selected make_shared requires nonthrowing concrete destruction");
    alignas(T) unsigned char bytes[sizeof(T)];
    T* object;
    template<class... Args>
    explicit block(Args&&... args) : control(&block::dispose_block),object(nullptr) {
        object=::new (inline_slot_detail::placement_address{static_cast<void*>(bytes)})
            T(cx::rt::forward<Args>(args)...);
    }
    ~block() noexcept { object->~T(); }
    block(const block&)=delete;
    block& operator=(const block&)=delete;
    static void dispose_block(control* base) noexcept {
        block* owned=static_cast<block*>(base);
        std::allocator<block> allocator;
        using traits=std::allocator_traits<std::allocator<block>>;
        traits::destroy(allocator,owned);
        traits::deallocate(allocator,owned,1);
    }
};
}

namespace std {
template<class T> class shared_ptr;
template<class T,class... Args> shared_ptr<T> make_shared(Args&&... args);

template<class T> class shared_ptr {
    static_assert(!cx::rt::native_shared_detail::array_type<T>::value &&
                  !cx::rt::is_reference<T>::value &&
                  !cx::rt::is_same<cx::rt::remove_cv_t<T>,void>::value,
                  "selected shared_ptr supports nonarray object views only");
    using control=cx::rt::native_shared_detail::control;
    T* view_=nullptr;
    control* group_=nullptr;
    template<class> friend class shared_ptr;
    template<class U,class... Args> friend shared_ptr<U> make_shared(Args&&... args);
    struct adopt {};
    shared_ptr(T* view,control* group,adopt) noexcept : view_(view),group_(group) {}

    void retain() noexcept {
        if(group_ && !group_->strong.try_retain())__builtin_trap();
    }
    void release() noexcept {
        control* current=group_;
        group_=nullptr;
        view_=nullptr;
        if(current && current->strong.release_one()==1)current->dispose(current);
    }
public:
    using element_type=T;
    constexpr shared_ptr() noexcept=default;
    constexpr shared_ptr(nullptr_t) noexcept {}
    shared_ptr(const shared_ptr& source) noexcept : view_(source.view_),group_(source.group_) {retain();}
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    shared_ptr(const shared_ptr<U>& source) noexcept : view_(source.view_),group_(source.group_) {retain();}
    shared_ptr(shared_ptr&& source) noexcept : view_(source.view_),group_(source.group_) {
        source.view_=nullptr;source.group_=nullptr;
    }
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    shared_ptr(shared_ptr<U>&& source) noexcept : view_(source.view_),group_(source.group_) {
        source.view_=nullptr;source.group_=nullptr;
    }
    ~shared_ptr() noexcept {release();}
    shared_ptr& operator=(const shared_ptr& source) noexcept {
        shared_ptr(source).swap(*this);return *this;
    }
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    shared_ptr& operator=(const shared_ptr<U>& source) noexcept {
        shared_ptr(source).swap(*this);return *this;
    }
    shared_ptr& operator=(shared_ptr&& source) noexcept {
        shared_ptr(cx::rt::move(source)).swap(*this);return *this;
    }
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    shared_ptr& operator=(shared_ptr<U>&& source) noexcept {
        shared_ptr(cx::rt::move(source)).swap(*this);return *this;
    }
    shared_ptr& operator=(nullptr_t) noexcept {reset();return *this;}
    void reset() noexcept {release();}
    void swap(shared_ptr& other) noexcept {
        T* v=view_;view_=other.view_;other.view_=v;
        control* c=group_;group_=other.group_;other.group_=c;
    }
    T* get() const noexcept {return view_;}
    T& operator*() const noexcept {return *view_;}
    T* operator->() const noexcept {return view_;}
    explicit operator bool() const noexcept {return view_!=nullptr;}
    long use_count() const noexcept {
        return group_?static_cast<long>(group_->strong.count()):0;
    }
};

template<class T,class... Args> shared_ptr<T> make_shared(Args&&... args) {
    using block=cx::rt::native_shared_detail::block<T>;
    std::allocator<block> allocator;
    using traits=std::allocator_traits<std::allocator<block>>;
    block* owned=traits::allocate(allocator,1);
    try {
        traits::construct(allocator,owned,cx::rt::forward<Args>(args)...);
    } catch(...) {
        // The concrete lifetime did not complete; only raw block
        // storage is reclaimed. Normal last-owner destruction never
        // runs for this failed construction.
        traits::deallocate(allocator,owned,1);
        throw;
    }
    return shared_ptr<T>(owned->object,owned,typename shared_ptr<T>::adopt{});
}
template<class T> bool operator==(const shared_ptr<T>& value,nullptr_t) noexcept {return !value;}
template<class T> bool operator==(nullptr_t,const shared_ptr<T>& value) noexcept {return !value;}
}
