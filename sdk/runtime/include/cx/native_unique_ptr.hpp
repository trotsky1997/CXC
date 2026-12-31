// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_allocator.hpp>
#include <utility>

namespace cx::rt::native_unique_detail {
// Explicit C cleanup functions used by archive, EVP and SQLite owners.
template<class D,class T> struct callback : false_type {};
template<class T> struct callback<void(*)(T*),T> : true_type {};
template<class T> struct callback<int(*)(T*),T> : true_type {};
template<class T> struct callback<void(*)(T*) noexcept,T> : true_type {};
template<class T> struct callback<int(*)(T*) noexcept,T> : true_type {};
using std::swap;
template<class D> concept swappable_deleter = requires(D& a,D& b) {
    { swap(a,b) } noexcept;
};
template<class D> void exchange_deleters(D& left,D& right) noexcept {
    swap(left,right);
}
template<class T> struct array_type : false_type {};
template<class T> struct array_type<T[]> : true_type {};
template<class T,std::size_t N> struct array_type<T[N]> : true_type {};
template<class D,class T,class=void> struct raw_deleter_pointer : true_type {};
template<class D,class T>
struct raw_deleter_pointer<D,T,void_t<typename D::pointer>> : is_same<typename D::pointer,T*> {};
}

// Finite raw single-object ownership in the selected Native memory scope.
// No fancy/reference deleter, array owner, heap-backed type erasure or shared
// ownership. The deleter is a live value and must not throw on disposal;
// ordinary Native cannot infer arbitrary captured deleter lifetime. The
// actual allocator deallocation lambda is admitted even without a noexcept
// spelling, since its disposal body uses the genuine nonthrowing deallocate.
// No Strict heap/borrow proof is implied.
namespace std {
template<class T> constexpr T* addressof(T& object) noexcept { return __builtin_addressof(object); }
template<class T> void addressof(const T&&)=delete;
template<class P> struct pointer_traits;
template<class T> struct pointer_traits<T*> {
    using pointer=T*;
    using element_type=T;
    using difference_type=ptrdiff_t;
    template<class U> using rebind=U*;
    template<class U=T> static constexpr pointer pointer_to(U& value) noexcept {
        static_assert(cx::rt::is_same<T,U>::value,"selected pointer_to requires the exact raw element");
        return std::addressof(value);
    }
};
template<class T> constexpr T* to_address(T* pointer) noexcept { return pointer; }

template<class T> struct default_delete {
    static_assert(!cx::rt::native_unique_detail::array_type<T>::value,"selected default_delete supports a single object");
    static_assert(!cx::rt::is_same<T,void>::value,"selected default_delete requires an object");
    constexpr default_delete() noexcept=default;
    template<class U> requires (__is_convertible(U*,T*))
    constexpr default_delete(const default_delete<U>&) noexcept {}
    void operator()(T* pointer) const noexcept {
        static_assert(sizeof(T)>0,"default_delete requires complete object");
        static_assert(alignof(T)<=16,"selected default_delete alignment exceeds actual allocation provider");
        delete pointer;
    }
};

template<class T,class D=default_delete<T>> class unique_ptr {
    static_assert(!cx::rt::native_unique_detail::array_type<T>::value,"selected unique_ptr supports single objects only");
    static_assert(!cx::rt::is_reference<T>::value && !cx::rt::is_same<T,void>::value,
                  "selected unique_ptr requires an object");
    static_assert(!cx::rt::is_reference<D>::value && cx::rt::is_same<D,cx::rt::remove_cv_t<D>>::value &&
                  (!cx::rt::is_pointer<D>::value || cx::rt::native_unique_detail::callback<D,T>::value),
                  "selected unique_ptr requires a concrete deleter or explicit T* callback");
    static_assert(cx::rt::native_unique_detail::raw_deleter_pointer<D,T>::value,
                  "selected unique_ptr requires a raw T* deleter pointer");
    static_assert(cx::rt::native_unique_detail::callback<D,T>::value ||
                  cx::rt::is_same<decltype(cx::rt::declval<D&>()(cx::rt::declval<T*>())),void>::value,
                  "selected unique_ptr requires a void disposal call");
    static_assert(__is_nothrow_destructible(D),"selected deleter destruction must be nonthrowing");
    D deleter_;
    T* pointer_;

public:
    using pointer=T*;
    using element_type=T;
    using deleter_type=D;

    unique_ptr() noexcept requires (!cx::rt::is_pointer<D>::value) : deleter_(),pointer_(nullptr) {
        static_assert(noexcept(D()),"selected default deleter construction must be nonthrowing");
    }
    template<class U=D> requires (!cx::rt::is_pointer<U>::value)
    unique_ptr(decltype(nullptr)) noexcept : unique_ptr() {}
    template<class U=D> requires (!cx::rt::is_pointer<U>::value)
    explicit unique_ptr(pointer value) noexcept : deleter_(),pointer_(value) {
        static_assert(noexcept(D()),"selected default deleter construction must be nonthrowing");
    }
    unique_ptr(pointer value,const D& deleter) noexcept : deleter_(deleter),pointer_(value) {
        static_assert(noexcept(D(cx::rt::declval<const D&>())),
                      "selected deleter copy must be nonthrowing");
    }
    unique_ptr(pointer value,D&& deleter) noexcept : deleter_(cx::rt::move(deleter)),pointer_(value) {
        static_assert(noexcept(D(cx::rt::declval<D&&>())),
                      "selected deleter move must be nonthrowing");
    }
    unique_ptr(const unique_ptr&)=delete;
    unique_ptr& operator=(const unique_ptr&)=delete;
    unique_ptr(unique_ptr&& other) noexcept
        : deleter_(cx::rt::move(other.deleter_)),pointer_(other.release()) {
        static_assert(noexcept(D(cx::rt::declval<D&&>())),
                      "selected deleter move must be nonthrowing");
    }
    template<class U,class E> requires (__is_convertible(U*,T*) && __is_convertible(E&&,D) &&
                                        __is_nothrow_constructible(D,E&&))
    unique_ptr(unique_ptr<U,E>&& other) noexcept
        : deleter_(cx::rt::move(other.get_deleter())),pointer_(other.release()) {}
    // The old value must be disposed by the original deleter. Preserve
    // the source deleter until after its pointer has been transferred.
    unique_ptr& operator=(unique_ptr&& other) noexcept
        requires (__is_nothrow_assignable(D&,D&&)) {
        if(this!=&other) {
            reset(other.release());
            deleter_=cx::rt::move(other.deleter_);
        }
        return *this;
    }
    unique_ptr& operator=(decltype(nullptr)) noexcept { reset();return *this; }
    template<class U,class E> requires (__is_convertible(U*,T*) && __is_nothrow_assignable(D&,E&&))
    unique_ptr& operator=(unique_ptr<U,E>&& other) noexcept {
        reset(other.release());
        deleter_=cx::rt::move(other.get_deleter());
        return *this;
    }
    ~unique_ptr() noexcept { reset(); }

    pointer get() const noexcept { return pointer_; }
    deleter_type& get_deleter() noexcept { return deleter_; }
    const deleter_type& get_deleter() const noexcept { return deleter_; }
    explicit operator bool() const noexcept { return pointer_!=nullptr; }
    T& operator*() const noexcept { return *pointer_; }
    pointer operator->() const noexcept { return pointer_; }
    void swap(unique_ptr& other) noexcept
        requires cx::rt::native_unique_detail::swappable_deleter<D> {
        if(this==&other)return;
        // Transport each deleter with its pointer, preserving ADL and
        // without disposing either object or requiring deleter assignment.
        cx::rt::native_unique_detail::exchange_deleters(deleter_,other.deleter_);
        pointer prior=pointer_;
        pointer_=other.pointer_;
        other.pointer_=prior;
    }
    pointer release() noexcept {
        pointer previous=pointer_;
        pointer_=nullptr;
        return previous;
    }
    void reset(pointer next=nullptr) noexcept {
        // Deliberately fail-safe for self-reset in this finite profile.
        if(next==pointer_) return;
        pointer previous=pointer_;
        pointer_=next;
        if(previous) deleter_(previous);
    }
};
template<class T,class D> void swap(unique_ptr<T,D>& left,unique_ptr<T,D>& right) noexcept
    requires cx::rt::native_unique_detail::swappable_deleter<D> {
    left.swap(right);
}
template<class T,class D> bool operator==(const unique_ptr<T,D>& owner,decltype(nullptr)) noexcept { return !owner; }
template<class T,class D> bool operator==(decltype(nullptr),const unique_ptr<T,D>& owner) noexcept { return !owner; }
template<class T,class D> bool operator!=(const unique_ptr<T,D>& owner,decltype(nullptr)) noexcept { return static_cast<bool>(owner); }
template<class T,class D> bool operator!=(decltype(nullptr),const unique_ptr<T,D>& owner) noexcept { return static_cast<bool>(owner); }

template<class T,class... Args> unique_ptr<T> make_unique(Args&&... args) {
    static_assert(!cx::rt::native_unique_detail::array_type<T>::value,"selected make_unique supports single objects only");
    static_assert(alignof(T)<=16,"selected make_unique alignment exceeds actual allocation provider");
    return unique_ptr<T>(new T(cx::rt::forward<Args>(args)...));
}

// Shared lifetime, polymorphic control and atomic/weak ownership remain
// unproved; these are declarations only, never a dummy owner or factory.
template<class T> class shared_ptr;
template<class T> class weak_ptr;
template<class T> class enable_shared_from_this;
} // namespace std
