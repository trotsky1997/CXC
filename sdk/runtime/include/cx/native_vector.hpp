// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <cx/inline_object_slot.hpp>
#include <cstddef>
#include <cstdlib>
#include <cx/utility_core.hpp>
#include <cx/algorithm_primitives.hpp>

namespace cx::rt::finite_vector_detail {

template<class> struct array_type : false_type {};
template<class T,std::size_t N> struct array_type<T[N]> : true_type {};
template<class T> struct array_type<T[]> : true_type {};

// The pointer/count/capacity layout itself does not contain a T.
// Permit a declared incomplete object element ONLY while establishing
// this inert shape. Do not query its layout or special members here.
// The independent packed Boolean specialization is not admitted.
template<class T> struct element_shape : bool_constant<
    is_same<T,remove_cv_t<T>>::value && !is_same<T,bool>::value &&
    !is_reference<T>::value && !array_type<T>::value && __is_object(T)> {};

// An ordered object stores pair<const Key,Value>. Its implicit move
// copies Key and can throw. Admit these records only when a genuine
// const copy can preserve the source throughout a failed relocation.
template<class T> struct keyed_copy : false_type {};
template<class K,class V> struct keyed_copy<pair<const K,V>>
    : bool_constant<__is_constructible(pair<const K,V>,const pair<const K,V>&)> {};
template<class T> struct moves_safely : bool_constant<noexcept(T(cx::rt::declval<T&&>()))> {};
template<class T> struct supported : bool_constant<
    element_shape<T>::value &&
    alignof(T)<=16 && (moves_safely<T>::value || keyed_copy<T>::value) &&
    noexcept(cx::rt::declval<T&>().~T())> {};

// Typed pointer conversion adjusts base addresses and preserves cv.
// ELF string tables and binary input preserve each byte, including NUL.
template<class T,class U> struct copy_range_element : bool_constant<
    is_same<T,U>::value ||
    (is_same<T,unsigned char>::value && is_same<U,char>::value) ||
    (is_same<T,char>::value && is_same<U,unsigned char>::value) ||
    (is_pointer<T>::value && is_pointer<U>::value && __is_convertible(U,T))> {};

// Counted string sources must be genuine const lvalues on both the
// contiguous and node-container paths. Explicit conversions are permitted
// because each destination object is direct-initialized from its source.
template<class T,class Ref> struct counted_string_input : false_type {};
template<class T> struct counted_string_input<T,const std::string&>
    : bool_constant<__is_class(T) && __is_constructible(T,const std::string&)> {};

// Genuine node-container lvalues and the selected pointer move adapter.
// Do not infer a contract for proxies or single-pass cursors.
template<class T,class It,class=void> struct forward_range : false_type {};
template<class T,class It>
struct forward_range<T,It,void_t<typename It::iterator_category,decltype(*declval<It&>())>>
    : bool_constant<
          (is_same<typename It::iterator_category,std::forward_iterator_tag>::value ||
           is_same<typename It::iterator_category,std::bidirectional_iterator_tag>::value ||
           is_same<typename It::iterator_category,std::random_access_iterator_tag>::value) &&
          (is_same<decltype(*declval<It&>()),const T&>::value ||
           is_same<decltype(*declval<It&>()),T&>::value ||
           counted_string_input<T,decltype(*declval<It&>())>::value ||
           is_same<It,std::move_iterator<T*>>::value ||
           is_same<It,std::move_iterator<const T*>>::value)> {};

// Selected const-wrapper and counted-string range constructors.
// Counted collections of 32/64-bit unsigned identifiers may directly
// construct a distinct class in each slot. Do not convert between
// arithmetic element types or accept mutable sources on this path.
template<class T,class U,class=void> struct wrapped_range_element : false_type {};
template<class T> struct wrapped_range_element<T,unsigned,void>
    : bool_constant<__is_class(T) && __is_constructible(T,const unsigned&)> {};
template<class T> struct wrapped_range_element<T,unsigned long,void>
    : bool_constant<__is_class(T) && __is_constructible(T,const unsigned long&)> {};
// JSON's array conversion constructs each value directly from a timing sample.
template<class T> struct wrapped_range_element<T,double,void>
    : bool_constant<__is_class(T) && __is_constructible(T,const double&)> {};
// A const string range can directly construct a distinct owning class.
// Every source remains live until the new owner has been committed.
template<class T> struct wrapped_range_element<T,std::string,void>
    : counted_string_input<T,const std::string&> {};
// Recursive value containers (such as ordered and sorted JSON) expose
// themselves as value_type. Cross-owner construction converts each
// array element through its actual const source constructor.
template<class T,class U,class=void> struct recursive_values : false_type {};
template<class T,class U> struct recursive_values<T,U,void_t<typename T::value_type,typename U::value_type>>
    : bool_constant<is_same<T,typename T::value_type>::value &&
                    is_same<U,typename U::value_type>::value> {};
template<class T,class U> struct wrapped_range_element<T,U,void_t<typename U::value_type>>
    : bool_constant<(is_same<T,typename U::value_type>::value || recursive_values<T,U>::value) &&
                    __is_constructible(T,const U&)> {};

template<class T> constexpr std::size_t maximum_count() noexcept {
    static_assert(supported<T>::value,"unsupported selected vector element lifetime");
    // Actual selected allocator has an additional PTRDIFF_MAX overhead
    // guard. First prove multiplication representability; no arbitrary
    // pointer/count or generic Strict proof is conferred by this guard.
    return (static_cast<std::size_t>(__PTRDIFF_MAX__) - 64)/sizeof(T);
}

template<class T> unsigned char* allocate_bytes(std::size_t count) noexcept {
    static_assert(supported<T>::value,"unsupported selected vector element lifetime");
    if (!count || count > maximum_count<T>()) return nullptr;
    return static_cast<unsigned char*>(std::malloc(count*sizeof(T)));
}

// Ordinary C++ allocated storage and genuine per-element placement
// lifetimes, using the same actual unique placement address as the
// proved inline lifetime helper. Only the live prefix is destroyed.
// malloc provides suitably aligned array storage for these checked
// complete types; no raw representation copy of a nontrivial string.
template<class T> class owner {
    static_assert(element_shape<T>::value,"unsupported selected vector element shape");
    unsigned char* bytes_ = nullptr;
    std::size_t size_ = 0;
    std::size_t cap_ = 0;
    using placement = inline_slot_detail::placement_address;

    static void* address(unsigned char* bytes,std::size_t i) noexcept {
        return static_cast<void*>(bytes+i*sizeof(T));
    }
    T* slot(std::size_t i) noexcept { return static_cast<T*>(address(bytes_,i)); }
    const T* slot(std::size_t i) const noexcept {
        return reinterpret_cast<const T*>(bytes_+i*sizeof(T));
    }
    static void destroy(T* value) noexcept { value->~T(); }
    static T* default_at(void* destination) {
        return ::new (placement{destination}) T();
    }
    static T* move_at(void* destination,T& source) noexcept {
        return ::new (placement{destination}) T(cx::rt::move(source));
    }

    template<class U>
    static bool copy_value(T& destination,const U& source) noexcept {
        if constexpr (is_same<T,std::string>::value) {
            if constexpr (is_same<remove_cv_t<U>,std::string>::value)
                return native_char_string_access::try_copy(destination,source);
            else {
                static_assert(is_same<remove_cv_t<U>,char*>::value ||
                              is_same<remove_cv_t<U>,const char*>::value,
                              "selected string vector range requires strings or C-string pointers");
                return native_char_string_access::try_copy_c_string(destination,source);
            }
        } else {
            static_assert(is_same<T,remove_cv_t<U>>::value,
                          "selected vector range requires the exact element type");
            destination = source;
            return true;
        }
    }

    template<class U>
    static T* copy_at(void* destination,const U& value) {
        if constexpr (is_same<T,std::string>::value) {
            // Preserve the exact existing fallible char owner clone.
            T* result=default_at(destination);
            if (!copy_value(*result,value)) { destroy(result); return nullptr; }
            return result;
        } else {
            static_assert(copy_range_element<T,remove_cv_t<U>>::value,
                          "unsupported selected vector range element conversion");
            // Actual copy construction (not default+assignment or raw
            // copying); a failed constructor starts no element lifetime.
            return ::new (placement{destination}) T(value);
        }
    }
    template<class U>
    bool copy_tail(const U& value) {
        if (!copy_at(address(bytes_,size_),value)) return false;
        ++size_;
        return true;
    }
    std::size_t growth(std::size_t required) const noexcept {
        const std::size_t limit = maximum_count<T>();
        std::size_t next = cap_ ? cap_ : 4;
        if (next > limit) next = limit;
        while (next < required) {
            if (next > limit/2) { next=limit; break; }
            next *= 2;
        }
        return next;
    }
    bool ensure(std::size_t required) {
        if (required > maximum_count<T>()) return false;
        return required <= cap_ || try_reserve(growth(required));
    }
    void publish_relocation(unsigned char* fresh,std::size_t requested,bool tail=false) {
        static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if constexpr(moves_safely<T>::value) {
            for (std::size_t i=0;i<size_;++i) {
                move_at(address(fresh,i),*slot(i));
                destroy(slot(i));
            }
            if (bytes_) std::free(bytes_);
            bytes_=fresh; cap_=requested;
        } else {
            owner staged;
            staged.bytes_=fresh;
            staged.cap_=requested;
            try {
                for(std::size_t i=0;i<size_;++i)staged.copy_tail(*slot(i));
            } catch(...) {
                // This slot was constructed before any prefix copies to
                // protect aliases. It is outside the staged live prefix.
                if(tail)destroy(staged.slot(size_));
                throw;
            }
            swap(staged);
        }
    }
    // Never leave holes in a live sequence when a key copy may throw.
    bool replace_records(std::size_t at,std::size_t removed,const owner& inserted) {
        owner next;
        const auto count=size_-removed+inserted.size_;
        if(!next.try_reserve(count>cap_ ? growth(count) : cap_))return false;
        for(std::size_t i=0;i<at;++i)next.copy_tail(*slot(i));
        for(std::size_t i=0;i<inserted.size_;++i)next.copy_tail(*inserted.slot(i));
        for(std::size_t i=at+removed;i<size_;++i)next.copy_tail(*slot(i));
        swap(next);
        return true;
    }
    // Allocate before relocating the live prefix. Both reserve and
    // shrink_to_fit retain all old addresses if allocation is refused.
    bool relocate(std::size_t requested) {
        static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (requested < size_) return false;
        unsigned char* fresh=allocate_bytes<T>(requested);
        if (!fresh) return false;
        publish_relocation(fresh,requested);
        return true;
    }
    // Move/destroy backwards into known vacant positions. No assignment
    // over a live destination and no overlapping raw representation move.
    void shift_right(std::size_t at,std::size_t count) noexcept {
        for (std::size_t i=size_;i>at;--i) {
            move_at(address(bytes_,i-1+count),*slot(i-1));
            destroy(slot(i-1));
        }
    }
    void publish_insert(std::size_t at,owner& staged) noexcept {
        const std::size_t n=staged.size_;
        shift_right(at,n);
        for (std::size_t i=0;i<n;++i)
            move_at(address(bytes_,at+i),*staged.slot(i));
        size_ += n;
    }

    template<class Input>
    static bool range_count(Input first,Input last,std::size_t& count) noexcept {
        static_assert(is_pointer<Input>::value, "finite vector accepts actual pointer ranges");
        if (first==last) { count=0; return true; }
        if (!first || !last) return false;
        // Input must be a valid same-array pointer range. This ordinary
        // precondition is not inferred from arbitrary pointer values.
        const auto distance=last-first;
        if (distance<0) return false;
        count=static_cast<std::size_t>(distance);
        return true;
    }
    template<class Input>
    bool build_range(Input first,Input last) {
        std::size_t n=0;
        if (!range_count(first,last,n) || !try_reserve(n)) return false;
        for (;first!=last;++first) if (!copy_tail(*first)) return false;
        return true;
    }

public:
    owner() noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime");}
    owner(const owner&) = delete;
    owner& operator=(const owner&) = delete;
    ~owner() noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime"); release(); }
    owner(owner&& other) noexcept : bytes_(other.bytes_),size_(other.size_),cap_(other.cap_) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        other.bytes_=nullptr; other.size_=other.cap_=0;
    }
    owner& operator=(owner&& other) noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (this!=&other) {
            release(); bytes_=other.bytes_; size_=other.size_; cap_=other.cap_;
            other.bytes_=nullptr; other.size_=other.cap_=0;
        }
        return *this;
    }
    void swap(owner& other) noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        owner temporary(cx::rt::move(*this));
        *this=cx::rt::move(other); other=cx::rt::move(temporary);
    }
    void clear() noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        while (size_) { --size_; destroy(slot(size_)); }
    }
    void release() noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        clear();
        if (bytes_) std::free(bytes_);
        bytes_=nullptr; cap_=0;
    }
    T* data() noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime"); return reinterpret_cast<T*>(bytes_); }
    const T* data() const noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime"); return reinterpret_cast<const T*>(bytes_); }
    std::size_t size() const noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime"); return size_; }
    std::size_t capacity() const noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime"); return cap_; }
    T& at(std::size_t i) noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime"); return *slot(i); }
    const T& at(std::size_t i) const noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime"); return *slot(i); }

    template<class Input>
    static bool range_size(Input first,Input last,std::size_t& n) noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        return range_count(first,last,n);
    }

    bool position(const T* value,std::size_t& index) const noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (value==data()) { index=0; return true; }
        if (!bytes_) return false;
        if (value==data()+size_) { index=size_; return true; }
        // Membership by equality, not subtraction from unrelated pointers.
        for (std::size_t i=1;i<size_;++i)
            if (value==slot(i)) { index=i; return true; }
        return false;
    }

    bool try_reserve(std::size_t requested) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (requested > maximum_count<T>()) return false;
        return requested <= cap_ || relocate(requested);
    }
    void shrink_to_fit() noexcept { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (!size_) release();
        else if (size_ < cap_) {
            if constexpr(moves_safely<T>::value) (void)relocate(size_);
            else try {(void)relocate(size_);}catch(...){} // non-binding request
        }
    }

    bool try_push_back(const T& value) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (size_==maximum_count<T>()) return false;
        if (size_<cap_) return copy_tail(value);
        // Single fresh storage allocation. Copy the possibly aliased
        // source into its final vacant position BEFORE moving any
        // existing element. Failure leaves pointer/capacity/size/value
        // unchanged; no extra staging allocation or nontrivial memcpy.
        const std::size_t requested=growth(size_+1);
        unsigned char* fresh=allocate_bytes<T>(requested);
        if (!fresh) return false;
        try {
            if (!copy_at(address(fresh,size_),value)) {
                std::free(fresh); return false;
            }
        } catch(...) { std::free(fresh); throw; }
        publish_relocation(fresh,requested,true);
        ++size_;
        return true;
    }
    template<class... Args> bool try_emplace_back(Args&&... args) {
        static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (size_==maximum_count<T>()) return false;
        // Arguments may refer to live elements or their subobjects.
        // Construct in the final tail slot while every old address is
        // still valid. A failed key copy rolls this tail back too.
        const bool growing=size_==cap_;
        const std::size_t requested=growing ? growth(size_+1) : cap_;
        unsigned char* destination=growing ? allocate_bytes<T>(requested) : bytes_;
        if (!destination) return false;
        try {
            ::new (placement{address(destination,size_)}) T(cx::rt::forward<Args>(args)...);
        } catch (...) {
            if (growing) std::free(destination);
            throw;
        }
        if (growing) publish_relocation(destination,requested,true);
        ++size_;
        return true;
    }
    bool try_push_back(T&& value) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if constexpr(!moves_safely<T>::value)return try_emplace_back(cx::rt::move(value));
        if (size_==maximum_count<T>()) return false;
        std::size_t alias=size_;
        bool same=false;
        if (size_==cap_) {
            const T* pointer=__builtin_addressof(value);
            for (std::size_t i=0;i<size_;++i)
                if (pointer==slot(i)) { alias=i; same=true; break; }
            if (!ensure(size_+1)) return false;
        }
        T& source=same ? *slot(alias) : value;
        move_at(address(bytes_,size_),source);
        ++size_; return true;
    }

    bool try_resize(std::size_t n) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (n>maximum_count<T>()) return false;
        if (n<size_) {
            while (size_>n) { --size_; destroy(slot(size_)); }
            return true;
        }
        if(n==size_)return true;
        if constexpr(noexcept(T())) {
            if (!ensure(n)) return false;
            while (size_<n) { default_at(address(bytes_,size_)); ++size_; }
        } else {
            // Throwing default construction cannot relocate the old
            // owner first. Stage every new lifetime, then publish by
            // nonthrowing move only after allocation has succeeded.
            owner tail;
            const auto extra=n-size_;
            if(!tail.try_reserve(extra))return false;
            while(tail.size_<extra) {
                default_at(address(tail.bytes_,tail.size_));++tail.size_;
            }
            return try_insert_staged(size_,tail);
        }
        return true;
    }
    bool try_resize(std::size_t n,const T& value) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (n<=size_) return try_resize(n);
        if (n>maximum_count<T>()) return false;
        owner staged;
        const std::size_t extra=n-size_;
        if (!staged.try_reserve(extra)) return false;
        for (std::size_t i=0;i<extra;++i) if (!staged.copy_tail(value)) return false;
        return try_insert_staged(size_,staged);
    }

    bool try_copy_from(const owner& source) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (this==&source) return true;
        owner staged;
        if (!staged.try_reserve(source.size_)) return false;
        for (std::size_t i=0;i<source.size_;++i)
            if (!staged.copy_tail(*source.slot(i))) return false;
        swap(staged); return true;
    }
    bool try_assign(std::size_t n,const T& value) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        owner staged;
        if (!staged.try_reserve(n)) return false;
        for (std::size_t i=0;i<n;++i) if (!staged.copy_tail(value)) return false;
        swap(staged); return true;
    }
    template<class Input>
    bool try_assign(Input first,Input last) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        owner staged;
        if (!staged.build_range(first,last)) return false;
        swap(staged); return true;
    }

    // Fresh destination only: construct the actual T from each foreign
    // const wrapper in its vacant slot. A throw destroys the staged live
    // prefix; the failing slot is never counted. A const wrapper may
    // genuinely transfer its mutable owner; source rollback is not promised.
    template<class U>
    bool try_construct_wrapped_range(const U* first,const U* last) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        static_assert(!is_same<T,std::string>::value && !is_same<T,U>::value &&
                      wrapped_range_element<T,U>::value,
                      "selected vector constructor requires an exact supported const wrapper");
        owner staged;
        std::size_t n=0;
        if (!range_count(first,last,n) || !staged.try_reserve(n)) return false;
        for (;first!=last;++first) {
            ::new (placement{address(staged.bytes_,staged.size_)}) T(*first);
            ++staged.size_;
        }
        swap(staged); return true;
    }

    bool try_insert(std::size_t at,const T& value) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (at>size_ || size_==maximum_count<T>()) return false;
        if(at==size_)return try_push_back(value);
        if constexpr(!moves_safely<T>::value)return try_insert_copies(at,1,value);
        if constexpr(is_same<T,std::string>::value) {
            T staged{};
            if (!copy_value(staged,value) || !ensure(size_+1)) return false;
            shift_right(at,1); move_at(address(bytes_,at),staged);
        } else {
            // Actual copy before any relocation; no default constructor
            // or assignment required of this complete element type.
            T staged(value);
            if(!ensure(size_+1))return false;
            shift_right(at,1);move_at(address(bytes_,at),staged);
        }
        ++size_; return true;
    }
    bool try_insert(std::size_t at,T&& value) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (at>size_ || size_==maximum_count<T>()) return false;
        if constexpr(!moves_safely<T>::value) {
            if(at==size_)return try_emplace_back(cx::rt::move(value));
            owner staged;
            return staged.try_emplace_back(cx::rt::move(value)) && replace_records(at,0,staged);
        }
        std::size_t alias=0;
        bool same=false;
        const T* pointer=__builtin_addressof(value);
        for (std::size_t i=0;i<size_;++i)
            if (pointer==slot(i)) { alias=i; same=true; break; }
        if (!ensure(size_+1)) return false;
        T staged(cx::rt::move(same ? *slot(alias) : value));
        shift_right(at,1); move_at(address(bytes_,at),staged); ++size_; return true;
    }
    bool try_insert_copies(std::size_t at,std::size_t n,const T& value) {
        static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (at>size_ || n>maximum_count<T>()-size_) return false;
        if (!n) return true;
        // The value can alias a live element. Complete all potentially
        // throwing copies before relocating or shifting that element.
        owner staged;
        return staged.try_assign(n,value) && try_insert_staged(at,staged);
    }
    bool try_insert_staged(std::size_t at,owner& staged) {
        static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (at>size_ || staged.size_>maximum_count<T>()-size_) return false;
        if (!staged.size_) return true;
        if constexpr(!moves_safely<T>::value)return replace_records(at,0,staged);
        if (!ensure(size_+staged.size_)) return false;
        publish_insert(at,staged);
        return true;
    }
    template<class Input>
    bool try_insert(std::size_t at,Input first,Input last) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        std::size_t n=0;
        if (at>size_ || !range_count(first,last,n) || n>maximum_count<T>()-size_) return false;
        if (!n) return true;
        if (at==size_ && n<=cap_-size_) {
            // A failed fallible copy removes only the just-constructed
            // suffix; the old owner and source range are unchanged.
            const std::size_t old=size_;
            try {
                for (;first!=last;++first) if (!copy_tail(*first)) {
                    while (size_>old) { --size_; destroy(slot(size_)); }
                    return false;
                }
            } catch(...) {
                while(size_>old) {--size_;destroy(slot(size_));}
                throw;
            }
            return true;
        }
        owner staged;
        return staged.build_range(first,last) && try_insert_staged(at,staged);
    }
    bool try_erase(std::size_t at,std::size_t n) { static_assert(supported<T>::value,"unsupported selected vector element lifetime");
        if (at>size_ || n>size_-at) return false;
        if (!n) return true;
        if constexpr(!moves_safely<T>::value) {
            if(at+n<size_)return replace_records(at,n,owner{});
        }
        for (std::size_t i=at;i<at+n;++i) destroy(slot(i));
        for (std::size_t i=at+n;i<size_;++i) {
            move_at(address(bytes_,i-n),*slot(i));
            destroy(slot(i));
        }
        size_-=n; return true;
    }
};

} // namespace cx::rt::finite_vector_detail

namespace std {
template<class T,class Alloc=allocator<T>> class vector;
template<class T> class vector<T,allocator<T>> {
    static_assert(cx::rt::finite_vector_detail::element_shape<T>::value,
                  "unsupported selected Native vector element shape");
    cx::rt::finite_vector_detail::owner<T> storage_;
    static void require(bool valid) { if (!valid) __builtin_trap(); }
    static void require_storage(bool accepted) { if(!accepted)throw bad_alloc(); }
    void check_length(size_t n) const {
        if(n>max_size())throw length_error("selected vector capacity exceeds max_size");
    }
    void check_append(size_t n) const {
        if(n>max_size()-size())throw length_error("selected vector capacity exceeds max_size");
    }
    template<class Input> size_t checked_range(Input first,Input last) const {
        size_t count=0;require(storage_.range_size(first,last,count));return count;
    }
    size_t index(const T* position) const {
        size_t result=0; require(storage_.position(position,result)); return result;
    }
    T* at_position(size_t i) noexcept { return i ? data()+i : data(); }
public:
    using value_type=T; using allocator_type=allocator<T>; using size_type=size_t;
    using difference_type=ptrdiff_t; using reference=T&; using const_reference=const T&;
    using pointer=T*; using const_pointer=const T*; using iterator=T*; using const_iterator=const T*;
    using reverse_iterator=std::reverse_iterator<iterator>;
    using const_reverse_iterator=std::reverse_iterator<const_iterator>;
    vector() noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");}
    ~vector() noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");}
    explicit vector(size_type n) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); resize(n); }
    vector(size_type n,const T& value) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); assign(n,value); }
    vector(initializer_list<T> elements) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); assign(elements); }
    template<class It> requires (cx::rt::finite_vector_detail::forward_range<T,It>::value)
    vector(It first,It last) {
        static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        for (;first!=last;++first) {
            if constexpr (cx::rt::is_same<decltype(*first),const std::string&>::value &&
                          !cx::rt::is_same<T,std::string>::value) emplace_back(*first);
            else push_back(*first);
        }
    }
    template<class Input,class = cx::rt::enable_if_t<cx::rt::is_pointer<Input>::value>>
    vector(Input first,Input last) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        using U=cx::rt::remove_cv_t<cx::rt::remove_pointer_t<Input>>;
        if constexpr (cx::rt::finite_vector_detail::copy_range_element<T,U>::value || cx::rt::is_same<T,std::string>::value)
            assign(first,last);
        else {
            constexpr bool admitted=cx::rt::is_same<Input,const U*>::value &&
                cx::rt::finite_vector_detail::wrapped_range_element<T,U>::value;
            static_assert(admitted,"selected vector constructor requires an exact supported const wrapper");
            if constexpr (admitted) {
                check_length(checked_range(first,last));
                require_storage(storage_.try_construct_wrapped_range(first,last));
            }
        }
    }
    vector(const vector& source) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); require_storage(storage_.try_copy_from(source.storage_)); }
    vector(vector&& source) noexcept : storage_(cx::rt::move(source.storage_)) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");}
    vector& operator=(const vector& source) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); require_storage(storage_.try_copy_from(source.storage_)); return *this; }
    vector& operator=(vector&& source) noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); storage_=cx::rt::move(source.storage_); return *this; }
    vector& operator=(initializer_list<T> elements) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); assign(elements); return *this; }

    size_type size() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return storage_.size(); }
    size_type capacity() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return storage_.capacity(); }
    size_type max_size() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return cx::rt::finite_vector_detail::maximum_count<T>(); }
    bool empty() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return size()==0; }
    pointer data() noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return storage_.data(); }
    const_pointer data() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return storage_.data(); }
    iterator begin() noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return data(); }
    const_iterator begin() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return data(); }
    iterator end() noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return at_position(size()); }
    const_iterator end() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return size() ? data()+size() : data(); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    const_reverse_iterator crend() const noexcept { return rend(); }
    const_iterator cbegin() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return begin(); }
    const_iterator cend() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return end(); }
    reference operator[](size_type i) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); require(i<size()); return storage_.at(i); }
    const_reference operator[](size_type i) const { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); require(i<size()); return storage_.at(i); }
    reference at(size_type i) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        if(i>=size())throw out_of_range("selected vector index exceeds size");
        return storage_.at(i);
    }
    const_reference at(size_type i) const { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        if(i>=size())throw out_of_range("selected vector index exceeds size");
        return storage_.at(i);
    }
    reference front() { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return (*this)[0]; }
    const_reference front() const { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return (*this)[0]; }
    reference back() { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); require(!empty()); return storage_.at(size()-1); }
    const_reference back() const { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); require(!empty()); return storage_.at(size()-1); }
    void reserve(size_type n) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); check_length(n);require_storage(storage_.try_reserve(n)); }
    void shrink_to_fit() noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); storage_.shrink_to_fit(); }
    void resize(size_type n) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); check_length(n);require_storage(storage_.try_resize(n)); }
    void resize(size_type n,const T& value) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); check_length(n);require_storage(storage_.try_resize(n,value)); }
    void clear() noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); storage_.clear(); }
    void push_back(const T& value) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); check_append(1);require_storage(storage_.try_push_back(value)); }
    void push_back(T&& value) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); check_append(1);require_storage(storage_.try_push_back(cx::rt::move(value))); }
    // Keep the exact-value path for direct rvalues and braced elements.
    reference emplace_back(T&& value) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); push_back(cx::rt::move(value)); return back(); }
    template<class... Args> reference emplace_back(Args&&... args) requires (__is_constructible(T,Args&&...)) {
        static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        check_append(1);
        require_storage(storage_.try_emplace_back(cx::rt::forward<Args>(args)...));
        return back();
    }
    void pop_back() { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); require(!empty()); require(storage_.try_erase(size()-1,1)); }
    void assign(size_type n,const T& value) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); check_length(n);require_storage(storage_.try_assign(n,value)); }
    // The real compiler-created const backing array lives through this
    // call. Copy it transactionally through the same checked range owner;
    // never retain the descriptor or borrow its element storage.
    void assign(initializer_list<T> elements) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        assign(elements.begin(),elements.end());
    }
    template<class It> requires (cx::rt::finite_vector_detail::forward_range<T,It>::value)
    void assign(It first,It last) {
        static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        vector staged(first,last);
        swap(staged);
    }
    template<class Input,class = cx::rt::enable_if_t<cx::rt::is_pointer<Input>::value>>
    void assign(Input first,Input last) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); check_length(checked_range(first,last));require_storage(storage_.try_assign(first,last)); }
    iterator insert(const_iterator position,const T& value) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        const size_type i=index(position); check_append(1);require_storage(storage_.try_insert(i,value)); return at_position(i);
    }
    iterator insert(const_iterator position,T&& value) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        const size_type i=index(position); check_append(1);require_storage(storage_.try_insert(i,cx::rt::move(value))); return at_position(i);
    }
    iterator insert(const_iterator position,size_type count,const T& value) {
        static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        const size_type i=index(position);
        check_append(count);
        require_storage(storage_.try_insert_copies(i,count,value));
        return at_position(i);
    }
    iterator insert(const_iterator position,initializer_list<T> elements) {
        static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        return insert(position,elements.begin(),elements.end());
    }
    template<class It> requires (cx::rt::finite_vector_detail::forward_range<T,It>::value)
    iterator insert(const_iterator position,It first,It last) {
        static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        const size_type i=index(position);
        vector staged(first,last);
        check_append(staged.size());
        require_storage(storage_.try_insert_staged(i,staged.storage_));
        return at_position(i);
    }
    template<class Input,class = cx::rt::enable_if_t<cx::rt::is_pointer<Input>::value>>
    iterator insert(const_iterator position,Input first,Input last) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        const size_type i=index(position); check_append(checked_range(first,last));require_storage(storage_.try_insert(i,first,last)); return at_position(i);
    }
    iterator erase(const_iterator position) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        const size_type i=index(position); require(storage_.try_erase(i,1)); return at_position(i);
    }
    iterator erase(const_iterator first,const_iterator last) { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime");
        const size_type a=index(first),b=index(last);
        require(b>=a && storage_.try_erase(a,b-a)); return at_position(a);
    }
    void swap(vector& other) noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); storage_.swap(other.storage_); }
    allocator_type get_allocator() const noexcept { static_assert(cx::rt::finite_vector_detail::supported<T>::value,"unsupported selected Native vector element lifetime"); return {}; }
};

} // namespace std

namespace std {
// The ordinary vector has a real contiguous erase range. Compact once
// before destroying the suffix. Its packed bool sibling has no such erase.
template<class T,class Predicate> requires (!cx::rt::is_same<T,bool>::value)
size_t erase_if(vector<T,allocator<T>>& values,Predicate predicate) {
    if(values.empty())return 0;
    auto first=cx::rt::algorithm::remove_if(values.begin(),values.end(),
                                           [&](T& value){return predicate(value);});
    const size_t removed=static_cast<size_t>(values.end()-first);
    values.erase(first,values.end());
    return removed;
}

template<class T,class U=T>
    requires (!cx::rt::is_same<T,bool>::value && requires(T& element,const U& x) { bool(element==x); })
size_t erase(vector<T,allocator<T>>& values,const U& target) {
    return std::erase_if(values,[&](T& element){return static_cast<bool>(element==target);});
}

// Exact selected byte owner equality required by the binary tuple
// consumer. Ordinary live elements only, never unused capacity, owner
// addresses or object representation.
inline bool operator==(const vector<unsigned char,allocator<unsigned char>>& left,
                       const vector<unsigned char,allocator<unsigned char>>& right) noexcept {
    static_assert(cx::rt::finite_vector_detail::supported<unsigned char>::value,
                  "unsupported selected Native vector byte lifetime");
    if(left.size()!=right.size())return false;
    const size_t count=left.size();
    for(size_t i=0;i<count;++i)
        if(left[i]!=right[i])return false;
    return true;
}

// No ordering by address. Compare only the common live prefix, then
// lengths. The binary payload compares unsigned bytes including NUL.
template<class T>
    requires ((__is_integral(T) && !cx::rt::is_same<T,bool>::value) ||
              (__is_class(T) && requires(const T& a, const T& b) { bool(a < b); }))
inline bool operator<(const vector<T,allocator<T>>& a, const vector<T,allocator<T>>& b)
    noexcept(cx::rt::is_same<T,unsigned char>::value) {
    const size_t common = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < common; ++i) {
        if (a[i] < b[i]) return true;
        if (b[i] < a[i]) return false;
    }
    return a.size() < b.size();
}

template<class T>
    requires ((__is_integral(T) && !cx::rt::is_same<T,bool>::value) ||
              (__is_class(T) && requires(const T& a, const T& b) { bool(a < b); }))
inline bool operator>(const vector<T,allocator<T>>& a, const vector<T,allocator<T>>& b)
    noexcept(cx::rt::is_same<T,unsigned char>::value) {
    return b < a;
}

// Compare live integer elements, excluding the distinct packed bool
// specialization. Class-valued arrays also compare directly. Allowing
// an implicit conversion of both arrays to their element (e.g. a JSON
// value) instead can recurse without ever comparing an element.
template<class T>
    requires ((__is_class(T) || __is_enum(T) || (__is_integral(T) && !cx::rt::is_same<T,bool>::value)) &&
              requires(const T& a, const T& b) { bool(a == b); })
inline bool operator==(const vector<T,allocator<T>>& left, const vector<T,allocator<T>>& right) {
    if (left.size() != right.size()) return false;
    for (size_t i = 0; i < left.size(); ++i)
        if (!(left[i] == right[i])) return false;
    return true;
}

} // namespace std

// The distinct selected packed specialization is not admitted by the
// generic contiguous object owner above.
#include <cx/native_vector_bool.hpp>
