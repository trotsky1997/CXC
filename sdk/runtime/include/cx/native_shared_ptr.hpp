// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native shared ownership requires -ffreestanding"
#endif
#include <cx/native_allocator.hpp>
#include <cx/native_exception_base.hpp>
#include "native_shared_count.hpp"

// A make_shared block hosts both the concrete object and its control.
// Destroy the object at the last strong release and reclaim the allocation
// only after every observer has released the control.
namespace cx::rt::native_shared_detail {
template<class> struct array_type : cx::rt::false_type {};
template<class T,std::size_t N> struct array_type<T[N]> : cx::rt::true_type {};
template<class T> struct array_type<T[]> : cx::rt::true_type {};
template<class To> void accepts_pointer(To*) noexcept;
template<class To,class From>
using implicit_pointer = decltype(accepts_pointer<To>(cx::rt::declval<From*>()));

struct control {
    using action=void (*)(control*) noexcept;
    strong_count strong;
    // One implicit observer belongs to the group of live strong owners.
    // Keep it until destruction completes. An embedded weak_ptr may itself
    // drop the final explicit observer during the object's destructor.
    strong_count observers;
    action dispose;
    action reclaim;
    control(action destroy,action free) noexcept : dispose(destroy),reclaim(free) {}
    void observe() noexcept {
        if(!observers.try_retain())__builtin_trap();
    }
    void unobserve() noexcept {
        if(observers.release_one()==1)reclaim(this);
    }
    void release() noexcept {
        if(strong.release_one()==1){
            dispose(this);
            unobserve();
        }
    }
};

// When adoption starts from new U, retain U even when an adjusted base
// pointer or a const/void view is exposed. Weak handles hold only this
// control after the concrete object's separate allocation is released.
template<class U> struct external : control {
    U* object;
    explicit external(U* p) noexcept : control(&external::dispose_object,&external::reclaim_block),object(p) {}
    static void dispose_object(control* base) noexcept {
        delete static_cast<external*>(base)->object;
    }
    static void reclaim_block(control* base) noexcept {
        delete static_cast<external*>(base);
    }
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
    explicit block(Args&&... args) : control(&block::dispose_object,&block::reclaim_block),object(nullptr) {
        object=::new (inline_slot_detail::placement_address{static_cast<void*>(bytes)})
            T(cx::rt::forward<Args>(args)...);
    }
    block(const block&)=delete;
    block& operator=(const block&)=delete;
    static void dispose_object(control* base) noexcept {
        static_cast<block*>(base)->object->~T();
    }
    static void reclaim_block(control* base) noexcept {
        block* owned=static_cast<block*>(base);
        std::allocator<block> allocator;
        using traits=std::allocator_traits<std::allocator<block>>;
        traits::destroy(allocator,owned);
        traits::deallocate(allocator,owned,1);
    }
};
}

namespace std {
class bad_weak_ptr : public exception {
public:
    const char* what() const noexcept override { return "bad_weak_ptr"; }
};
template<class T> class enable_shared_from_this;
template<class T> class shared_ptr;
template<class T> class weak_ptr;
template<class T,class... Args> shared_ptr<T> make_shared(Args&&... args);

template<class T> class shared_ptr {
    static_assert(!cx::rt::native_shared_detail::array_type<T>::value &&
                  !cx::rt::is_reference<T>::value,
                  "selected shared_ptr supports nonarray object or erased views");
    using control=cx::rt::native_shared_detail::control;
    T* view_=nullptr;
    control* group_=nullptr;
    template<class> friend class shared_ptr;
    template<class> friend class weak_ptr;
    template<class U,class... Args> friend shared_ptr<U> make_shared(Args&&... args);
    struct adopt {};
    shared_ptr(T* view,control* group,adopt) noexcept : view_(view),group_(group) {}

    // Invoke the hidden friend only for an accessible, unambiguous base.
    // Copies and aliasing views never establish a second association.
    template<class U> void bind_self(U* source) noexcept {
        if constexpr(requires { __cx_shared_base(source); }) {
            if(source)__cx_shared_base(source)->bind_owner(*this,source);
        }
    }
    void retain() noexcept {
        if(group_ && !group_->strong.try_retain())__builtin_trap();
    }
    void release() noexcept {
        control* current=group_;
        group_=nullptr;
        view_=nullptr;
        if(current)current->release();
    }
public:
    using element_type=T;
    using weak_type=weak_ptr<T>;
    constexpr shared_ptr() noexcept=default;
    constexpr shared_ptr(nullptr_t) noexcept {}
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
        requires (__is_object(U) && !cx::rt::native_shared_detail::array_type<U>::value &&
                  requires(U* p) { sizeof(U); delete p; })
    explicit shared_ptr(U* source) : view_(source) {
        try {
            group_=new cx::rt::native_shared_detail::external<U>(source);
            bind_self(source);
        } catch(...) {
            delete source;
            throw;
        }
    }
    template<class U>
    shared_ptr(const shared_ptr<U>& source,T* alias) noexcept : view_(alias),group_(source.group_) {
        retain();
    }
    template<class U>
    shared_ptr(shared_ptr<U>&& source,T* alias) noexcept : view_(alias),group_(source.group_) {
        source.view_=nullptr;source.group_=nullptr;
    }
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
    template<class U> requires requires(U* p) { shared_ptr(p); }
    void reset(U* p) {shared_ptr(p).swap(*this);}
    void swap(shared_ptr& other) noexcept {
        T* v=view_;view_=other.view_;other.view_=v;
        control* c=group_;group_=other.group_;other.group_=c;
    }
    T* get() const noexcept {return view_;}
    __add_lvalue_reference(T) operator*() const noexcept requires (!__is_void(T)) {return *view_;}
    T* operator->() const noexcept {return view_;}
    explicit operator bool() const noexcept {return view_!=nullptr;}
    long use_count() const noexcept {
        return group_?static_cast<long>(group_->strong.count()):0;
    }
};

template<class T,class U> requires requires(U* p) { static_cast<T*>(p); }
shared_ptr<T> static_pointer_cast(const shared_ptr<U>& value) noexcept {
    return shared_ptr<T>(value,static_cast<T*>(value.get()));
}
template<class T,class U> requires requires(U* p) { static_cast<T*>(p); }
shared_ptr<T> static_pointer_cast(shared_ptr<U>&& value) noexcept {
    T* view=static_cast<T*>(value.get());
    return shared_ptr<T>(cx::rt::move(value),view);
}

template<class T> class weak_ptr {
    static_assert(!cx::rt::native_shared_detail::array_type<T>::value &&
                  !cx::rt::is_reference<T>::value,
                  "selected weak_ptr supports nonarray object or erased views");
    template<class> friend class weak_ptr;
    T* view_=nullptr;
    cx::rt::native_shared_detail::control* group_=nullptr;
public:
    using element_type=T;
    constexpr weak_ptr() noexcept=default;
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    weak_ptr(const shared_ptr<U>& owner) noexcept : view_(owner.view_),group_(owner.group_) {
        if(group_)group_->observe();
    }
    weak_ptr(const weak_ptr& source) noexcept : view_(source.view_),group_(source.group_) {
        if(group_)group_->observe();
    }
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    weak_ptr(const weak_ptr<U>& source) noexcept : group_(source.group_) {
        // Adjusting a virtual base pointer may read the object's vptr.
        // Lock before conversion and leave a null view after expiry.
        auto hold=source.lock();
        view_=hold.get();
        if(group_)group_->observe();
    }
    weak_ptr(weak_ptr&& source) noexcept : view_(source.view_),group_(source.group_) {
        source.view_=nullptr;source.group_=nullptr;
    }
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    weak_ptr(weak_ptr<U>&& source) noexcept : weak_ptr(source) {source.reset();}
    ~weak_ptr() noexcept {if(group_)group_->unobserve();}
    weak_ptr& operator=(const weak_ptr& source) noexcept {
        weak_ptr(source).swap(*this);return *this;
    }
    weak_ptr& operator=(weak_ptr&& source) noexcept {
        weak_ptr(cx::rt::move(source)).swap(*this);return *this;
    }
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    weak_ptr& operator=(const shared_ptr<U>& source) noexcept {
        weak_ptr(source).swap(*this);return *this;
    }
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    weak_ptr& operator=(const weak_ptr<U>& source) noexcept {
        weak_ptr(source).swap(*this);return *this;
    }
    template<class U,class=cx::rt::native_shared_detail::implicit_pointer<T,U>>
    weak_ptr& operator=(weak_ptr<U>&& source) noexcept {
        weak_ptr(cx::rt::move(source)).swap(*this);return *this;
    }
    void reset() noexcept {weak_ptr().swap(*this);}
    void swap(weak_ptr& other) noexcept {
        T* v=view_;view_=other.view_;other.view_=v;
        auto* c=group_;group_=other.group_;other.group_=c;
    }
    long use_count() const noexcept {
        return group_?static_cast<long>(group_->strong.count()):0;
    }
    bool expired() const noexcept {return use_count()==0;}
    shared_ptr<T> lock() const noexcept {
        // try_retain uses compare-exchange and never increments zero.
        if(group_&&group_->strong.try_retain())
            return shared_ptr<T>(view_,group_,typename shared_ptr<T>::adopt{});
        return {};
    }
};

template<class T> class enable_shared_from_this {
    mutable weak_ptr<T> weak_;
    template<class> friend class shared_ptr;
    friend const enable_shared_from_this* __cx_shared_base(const enable_shared_from_this* base) noexcept {
        return base;
    }
    template<class U,class V>
    void bind_owner(const shared_ptr<U>& owner,V* object) const noexcept {
        using Raw=cx::rt::remove_cv_t<V>;
        if constexpr(__is_convertible(Raw*,T*)) {
            if(weak_.expired())weak_=shared_ptr<T>(owner,const_cast<Raw*>(object));
        }
    }
    shared_ptr<T> acquire() const {
        auto result=weak_.lock();
        if(!result)throw bad_weak_ptr();
        return result;
    }
protected:
    constexpr enable_shared_from_this() noexcept=default;
    constexpr enable_shared_from_this(const enable_shared_from_this&) noexcept {}
    enable_shared_from_this& operator=(const enable_shared_from_this&) noexcept {return *this;}
    ~enable_shared_from_this()=default;
public:
    shared_ptr<T> shared_from_this() {return acquire();}
    shared_ptr<const T> shared_from_this() const {return acquire();}
    weak_ptr<T> weak_from_this() noexcept {return weak_;}
    weak_ptr<const T> weak_from_this() const noexcept {return weak_;}
};

template<class T,class... Args> shared_ptr<T> make_shared(Args&&... args) {
    // Construct unqualified storage once, exposing only the requested view.
    using block=cx::rt::native_shared_detail::block<typename cx::rt::remove_const<T>::type>;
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
    shared_ptr<T> result(owned->object,owned,typename shared_ptr<T>::adopt{});
    result.bind_self(owned->object);
    return result;
}
// Native pointer equality performs the required base adjustment, including
// a nonzero second base. Comparing raw integer addresses would lose it.
template<class T,class U> requires requires(T* a,U* b) { a == b; }
bool operator==(const shared_ptr<T>& a,const shared_ptr<U>& b) noexcept {
    return a.get() == b.get();
}
template<class T> bool operator==(const shared_ptr<T>& value,nullptr_t) noexcept {return !value;}
template<class T> bool operator==(nullptr_t,const shared_ptr<T>& value) noexcept {return !value;}
}
