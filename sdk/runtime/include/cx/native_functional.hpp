// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/functional_core.hpp>
#include <cx/floating_hash_core.hpp>
#include <cx/text_hash_core.hpp>
#include <cx/copyable_enum_callback.hpp>
#include <cx/native_exception_base.hpp>
#include <string>
#include <string_view>

// Selected freestanding functional component. Direct callbacks own their
// targets. Signature qualifiers and member-pointer invocation are outside
// this profile. No include_next or host library.
namespace std {
using cx::rt::invoke;
using cx::rt::reference_wrapper;
using cx::rt::ref;
using cx::rt::cref;


template<class T=void> struct less : cx::rt::less<T> {
    static_assert(!cx::rt::is_pointer<T>::value,"selected less does not provide pointer total ordering");
};
// The installed Linux x86-64 ABI has flat, unsigned object addresses.
// Do not form a difference or dereference either pointer. During constant
// evaluation only the language's own permitted comparisons are available.
template<class T> struct less<T*> {
    static_assert(__is_object(T)||cx::rt::is_same<cx::rt::remove_cv_t<T>,void>::value,
                  "selected pointer order requires object or void pointers");
    constexpr bool operator()(T* left,T* right) const noexcept {
        if (__builtin_is_constant_evaluated()) return left < right;
        return reinterpret_cast<uintptr_t>(left)<reinterpret_cast<uintptr_t>(right);
    }
};
template<> struct less<void> {
    using is_transparent=void;
    template<class L,class R>
    constexpr auto operator()(L&& left,R&& right) const
        -> decltype(cx::rt::less<void>{}(cx::rt::forward<L>(left),cx::rt::forward<R>(right))) {
        using A=cx::rt::remove_cvref_t<L>;
        using B=cx::rt::remove_cvref_t<R>;
        // Heterogeneous map lookup compares a live C string with a
        // counted key by value. Never order two addresses this way.
        if constexpr (cx::rt::is_same<A,string>::value &&
                      (cx::rt::is_same<B,char*>::value || cx::rt::is_same<B,const char*>::value))
            return left.compare(right)<0;
        else if constexpr (cx::rt::is_same<B,string>::value &&
                           (cx::rt::is_same<A,char*>::value || cx::rt::is_same<A,const char*>::value))
            return right.compare(left)>0;
        else {
            static_assert(!cx::rt::is_pointer<A>::value && !cx::rt::is_pointer<B>::value,
                          "selected less does not provide pointer total ordering");
            return cx::rt::less<void>{}(cx::rt::forward<L>(left),cx::rt::forward<R>(right));
        }
    }
};
template<class T=void> struct greater {
    constexpr bool operator()(const T& left,const T& right) const {
        return static_cast<bool>(left > right);
    }
};
template<> struct greater<void> {
    using is_transparent=void;
    template<class L,class R>
    constexpr auto operator()(L&& left,R&& right) const
        -> decltype(cx::rt::forward<L>(left)>cx::rt::forward<R>(right)) {
        using A=cx::rt::remove_cvref_t<L>;
        using B=cx::rt::remove_cvref_t<R>;
        if constexpr(cx::rt::is_pointer<A>::value && cx::rt::is_same<A,B>::value)
            return std::less<A>{}(right,left);
        else return cx::rt::forward<L>(left)>cx::rt::forward<R>(right);
    }
};
template<class T> struct greater<T*> {
    constexpr bool operator()(T* left,T* right) const noexcept {
        return std::less<T*>{}(right,left);
    }
};
template<class T=void> struct equal_to : cx::rt::equal_to<T> {
    static_assert(!cx::rt::is_pointer<T>::value,"selected equal_to requires nonpointer operands");
};
template<class T> struct equal_to<T*> {
    constexpr bool operator()(T* left,T* right)const noexcept {return left==right;}
};
template<> struct equal_to<void> {
    using is_transparent=void;
    template<class L,class R>
    constexpr auto operator()(L&& left,R&& right) const
        -> decltype(cx::rt::equal_to<void>{}(cx::rt::forward<L>(left),cx::rt::forward<R>(right))) {
        static_assert(!cx::rt::is_pointer<cx::rt::remove_cvref_t<L>>::value &&
                      !cx::rt::is_pointer<cx::rt::remove_cvref_t<R>>::value,
                      "selected equal_to requires nonpointer operands");
        return cx::rt::equal_to<void>{}(cx::rt::forward<L>(left),cx::rt::forward<R>(right));
    }
};

// Class primary (not an alias) so actual user/library specializations are
// possible; only the actual vendor-required finite types are supplied.
template<class T> struct hash;
// Values are addresses in the selected LP64 process. No pointee access
// or completeness requirement; a key is valid only for its actual lifetime.
template<class T> struct hash<T*> {
    size_t operator()(T* value)const noexcept {
        return cx::rt::scalar_hash<uint64_t>{}(reinterpret_cast<uint64_t>(value));
    }
};
template<> struct hash<string_view> {
    size_t operator()(string_view value)const noexcept {
        return cx::rt::char_text_hash(value.data(),value.size());
    }
};
template<> struct hash<bool> : cx::rt::scalar_hash<bool> {};
template<> struct hash<int32_t> {
    constexpr size_t operator()(int32_t value)const noexcept {
        return cx::rt::scalar_hash<int64_t>{}(static_cast<int64_t>(value));
    }
};
template<> struct hash<uint32_t> {
    constexpr size_t operator()(uint32_t value)const noexcept {
        return cx::rt::scalar_hash<uint64_t>{}(static_cast<uint64_t>(value));
    }
};
template<> struct hash<int64_t> : cx::rt::scalar_hash<int64_t> {};
template<> struct hash<uint64_t> : cx::rt::scalar_hash<uint64_t> {};
template<> struct hash<uint8_t> : cx::rt::scalar_hash<uint8_t> {};
template<> struct hash<uint16_t> {
    constexpr size_t operator()(uint16_t value)const noexcept {
        return cx::rt::scalar_hash<uint64_t>{}(static_cast<uint64_t>(value));
    }
};
template<> struct hash<double> : cx::rt::scalar_hash<double> {};
template<> struct hash<string> {
    size_t operator()(const string& value) const noexcept {
        return cx::rt::char_text_hash(value.data(),value.size());
    }
};

// Direct callbacks for ordinary Native consumers. A typed allocation holds a
// copy of the decayed target, with separate clone, call and destruction
// thunks. Existing constrained parser and spelling specializations below
// keep their inline layout and narrow admission rules.
template<class Signature> class function;
template<class R,class... Args> class function<R(Args...)> {
    using Invoke=R(*)(void*,Args&&...);
    using Clone=void*(*)(const void*);
    using Destroy=void(*)(void*) noexcept;
    void* object_=nullptr;
    Invoke invoke_=nullptr;
    Clone clone_=nullptr;
    Destroy destroy_=nullptr;

    template<class F> static constexpr bool compatible() {
        if constexpr(!requires(F& target){target(cx::rt::declval<Args>()...);})return false;
        else if constexpr(cx::rt::is_same<R,void>::value)return true;
        else {
            using Result=decltype(cx::rt::declval<F&>()(cx::rt::declval<Args>()...));
            // Never publish a reference to a converted temporary.
            if constexpr(cx::rt::is_reference<R>::value)
                return cx::rt::is_reference<Result>::value &&
                    __is_convertible(Result,R) &&
                    __is_convertible(cx::rt::remove_reference_t<Result>*,cx::rt::remove_reference_t<R>*);
            else return __is_convertible(Result,R);
        }
    }
    template<class F> static R call(void* p,Args&&... args) {
        if constexpr(cx::rt::is_same<R,void>::value) {
            (*static_cast<F*>(p))(cx::rt::forward<Args>(args)...);
        } else return (*static_cast<F*>(p))(cx::rt::forward<Args>(args)...);
    }
    template<class F> static void* copy(const void* p) {
        return ::new F(*static_cast<const F*>(p));
    }
    template<class F> static void destroy(void* p) noexcept {
        ::delete static_cast<F*>(p);
    }
    void clear() noexcept {
        void* old=object_;
        Destroy release=destroy_;
        object_=nullptr;
        invoke_=nullptr;
        clone_=nullptr;
        destroy_=nullptr;
        if(old)release(old);
    }
public:
    using result_type=R;
    function() noexcept=default;
    function(decltype(nullptr)) noexcept {}
    function(const function& other) {
        if(other.object_) {
            object_=other.clone_(other.object_);
            invoke_=other.invoke_;
            clone_=other.clone_;
            destroy_=other.destroy_;
        }
    }
    function(function&& other) noexcept {swap(other);}
    template<class F,class D=__decay(F)>
        requires(!cx::rt::is_same<D,function>::value &&
                 !cx::rt::is_same<D,decltype(nullptr)>::value &&
                 __is_constructible(D,const D&) && __is_constructible(D,F&&) && compatible<D>())
    function(F&& target) {
        static_assert(alignof(D)<=16,"selected callback target is over-aligned");
        if constexpr(cx::rt::is_pointer<D>::value) {
            D value=target;
            if(!value)return;
        }
        object_=::new D(cx::rt::forward<F>(target));
        invoke_=&call<D>;
        clone_=&copy<D>;
        destroy_=&destroy<D>;
    }
    ~function() noexcept {clear();}
    function& operator=(decltype(nullptr)) noexcept {clear();return *this;}
    function& operator=(const function& other) {
        if(this!=&other){function temp(other);swap(temp);}
        return *this;
    }
    function& operator=(function&& other) noexcept {
        if(this!=&other){clear();swap(other);}
        return *this;
    }
    void swap(function& other) noexcept {
        auto old=object_;object_=other.object_;other.object_=old;
        auto invoke=invoke_;invoke_=other.invoke_;other.invoke_=invoke;
        auto clone=clone_;clone_=other.clone_;other.clone_=clone;
        auto destroy=destroy_;destroy_=other.destroy_;other.destroy_=destroy;
    }
    explicit operator bool() const noexcept {return object_!=nullptr;}
    friend bool operator==(const function& value,decltype(nullptr)) noexcept {return !value;}
    R operator()(Args... args) const {
        if(!object_)throw bad_function_call{};
        if constexpr(cx::rt::is_same<R,void>::value)
            invoke_(object_,cx::rt::forward<Args>(args)...);
        else return invoke_(object_,cx::rt::forward<Args>(args)...);
    }
};

// Exact actual parser callback signature. The inline owner's static
// constraints admit only genuinely const-callable finite nonthrowing
// copy/move/destroy targets; invocation can throw and is not swallowed.
template<class Event,class Context> class function<bool(int,Event,Context&)> {
    using Owner=cx::rt::copyable_throwing_enum_callback<Event,Context>;
    Owner owner_;
public:
    function() noexcept=default;
    function(decltype(nullptr)) noexcept {}
    function(const function& other) noexcept : owner_(other.owner_) {}
    function(function&& other) noexcept : owner_(cx::rt::move(other.owner_)) {}
    function& operator=(const function&)=delete;
    function& operator=(function&&)=delete;
    ~function() noexcept=default;

    template<class F>
        requires(!cx::rt::is_same<cx::rt::remove_cvref_t<F>,function>::value &&
                 !cx::rt::is_same<cx::rt::remove_cvref_t<F>,decltype(nullptr)>::value)
    function(F&& target) noexcept {
        using T=cx::rt::remove_cvref_t<F>;
        static_assert(!cx::rt::is_pointer<T>::value,"selected function requires a finite callable object");
        if constexpr(cx::rt::is_lvalue_reference<F>::value) owner_.emplace_copy(target);
        else owner_.emplace(cx::rt::forward<F>(target));
    }

    explicit operator bool() const noexcept { return static_cast<bool>(owner_); }

    bool operator()(int depth,Event event,Context& context) const {
        bool observed=false;
        if(!owner_.try_invoke(observed,depth,event,context)) throw bad_function_call{};
        return observed;
    }
};

// Editor spelling callback. The signature borrows a pointer only for
// invocation. Its owned target and returned string have distinct lives.
template<class T> class function<string(const T*)>
    : private cx::rt::copyable_callback_detail::owner<string(*)(const void*,const T*)> {
    using Base=cx::rt::copyable_callback_detail::owner<string(*)(const void*,const T*)>;
    template<class F> static string invoke(const void* object,const T* value) {
        return (*static_cast<const F*>(object))(value);
    }
public:
    function() noexcept=default;
    function(decltype(nullptr)) noexcept {}
    function(const function&) noexcept=default;
    function(function&&) noexcept=default;
    function& operator=(const function&)=delete;
    function& operator=(function&&)=delete;
    template<class F>
        requires(!cx::rt::is_same<cx::rt::remove_cvref_t<F>,function>::value &&
                 !cx::rt::is_same<cx::rt::remove_cvref_t<F>,decltype(nullptr)>::value)
    function(F&& target) noexcept {
        using U=cx::rt::remove_cvref_t<F>;
        static_assert(__is_class(U)&&cx::rt::is_same<decltype(cx::rt::declval<const U&>()(cx::rt::declval<const T*&>())),string>::value,
                      "selected spelling callback requires a const callable returning string");
        if constexpr(cx::rt::is_lvalue_reference<F>::value)
            Base::template construct_target<U>(static_cast<const U&>(target),&invoke<U>);
        else Base::template construct_target<U>(cx::rt::forward<F>(target),&invoke<U>);
    }
    explicit operator bool() const noexcept {return this->object()!=nullptr;}
    string operator()(const T* value) const {
        if(!this->object())throw bad_function_call{};
        return this->invoker()(this->object(),value);
    }
};

} // namespace std
