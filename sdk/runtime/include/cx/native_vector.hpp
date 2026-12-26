// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <initializer_list>
#include <cx/inline_object_slot.hpp>
#include <cstddef>
#include <cstdlib>
#include <cx/utility_core.hpp>

namespace cx::rt::finite_vector_detail {

template<class T> struct supported : bool_constant<
    is_same<T,std::string>::value || is_same<T,char*>::value ||
    is_same<T,std::size_t>::value || is_same<T,unsigned char>::value> {};

template<class T> constexpr std::size_t maximum_count() noexcept {
    // Actual selected allocator has an additional PTRDIFF_MAX overhead
    // guard. First prove multiplication representability; no arbitrary
    // pointer/count or generic Strict proof is conferred by this guard.
    return (static_cast<std::size_t>(__PTRDIFF_MAX__) - 64)/sizeof(T);
}

template<class T> unsigned char* allocate_bytes(std::size_t count) noexcept {
    if (!count || count > maximum_count<T>()) return nullptr;
    return static_cast<unsigned char*>(std::malloc(count*sizeof(T)));
}

// Explicit actual allocator for the four selected element types.
template<class T> struct allocator_impl {
    static_assert(supported<T>::value);
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    T* allocate(size_type count) {
        if (count > maximum_count<T>()) __builtin_trap();
        void* bytes = std::malloc(count*sizeof(T));
        if (!bytes) __builtin_trap();
        return static_cast<T*>(bytes);
    }
    void deallocate(T* bytes,size_type) noexcept { std::free(bytes); }
    constexpr bool operator==(const allocator_impl&) const noexcept { return true; }
};

// Ordinary C++ allocated storage and genuine per-element placement
// lifetimes, using the same actual unique placement address as the
// proved inline lifetime helper. Only the live prefix is destroyed.
// malloc provides suitably aligned array storage for these finite
// types; no raw representation copy of a nontrivial string.
template<class T> class owner {
    static_assert(supported<T>::value, "unsupported selected finite vector element type");
    static_assert(alignof(T) <= 16);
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
    static void destroy(T* value) noexcept {
        if constexpr (is_same<T,std::string>::value) value->~T();
    }
    static T* default_at(void* destination) noexcept {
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
    bool copy_tail(const U& value) noexcept {
        T* result = default_at(address(bytes_,size_));
        if (!copy_value(*result,value)) { destroy(result); return false; }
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
    bool ensure(std::size_t required) noexcept {
        if (required > maximum_count<T>()) return false;
        return required <= cap_ || try_reserve(growth(required));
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
        return count<=maximum_count<T>();
    }
    template<class Input>
    bool build_range(Input first,Input last) noexcept {
        std::size_t n=0;
        if (!range_count(first,last,n) || !try_reserve(n)) return false;
        for (;first!=last;++first) if (!copy_tail(*first)) return false;
        return true;
    }

public:
    owner() noexcept = default;
    owner(const owner&) = delete;
    owner& operator=(const owner&) = delete;
    ~owner() noexcept { release(); }
    owner(owner&& other) noexcept : bytes_(other.bytes_),size_(other.size_),cap_(other.cap_) {
        other.bytes_=nullptr; other.size_=other.cap_=0;
    }
    owner& operator=(owner&& other) noexcept {
        if (this!=&other) {
            release(); bytes_=other.bytes_; size_=other.size_; cap_=other.cap_;
            other.bytes_=nullptr; other.size_=other.cap_=0;
        }
        return *this;
    }
    void swap(owner& other) noexcept {
        owner temporary(cx::rt::move(*this));
        *this=cx::rt::move(other); other=cx::rt::move(temporary);
    }
    void clear() noexcept {
        while (size_) { --size_; destroy(slot(size_)); }
    }
    void release() noexcept {
        clear();
        if (bytes_) std::free(bytes_);
        bytes_=nullptr; cap_=0;
    }
    T* data() noexcept { return reinterpret_cast<T*>(bytes_); }
    const T* data() const noexcept { return reinterpret_cast<const T*>(bytes_); }
    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return cap_; }
    T& at(std::size_t i) noexcept { return *slot(i); }
    const T& at(std::size_t i) const noexcept { return *slot(i); }

    bool position(const T* value,std::size_t& index) const noexcept {
        if (value==data()) { index=0; return true; }
        if (!bytes_) return false;
        if (value==data()+size_) { index=size_; return true; }
        // Membership by equality, not subtraction from unrelated pointers.
        for (std::size_t i=1;i<size_;++i)
            if (value==slot(i)) { index=i; return true; }
        return false;
    }

    bool try_reserve(std::size_t requested) noexcept {
        if (requested > maximum_count<T>()) return false;
        if (requested <= cap_) return true;
        unsigned char* fresh=allocate_bytes<T>(requested);
        if (!fresh) return false;
        for (std::size_t i=0;i<size_;++i) {
            move_at(address(fresh,i),*slot(i));
            destroy(slot(i));
        }
        if (bytes_) std::free(bytes_);
        bytes_=fresh; cap_=requested;
        return true;
    }

    bool try_push_back(const T& value) noexcept {
        if (size_==maximum_count<T>()) return false;
        if (size_<cap_) return copy_tail(value);
        // Source may alias the existing vector. Clone before any growth;
        // a failed copy or allocation leaves the original vector live.
        T staged{};
        if (!copy_value(staged,value) || !ensure(size_+1)) return false;
        move_at(address(bytes_,size_),staged); ++size_; return true;
    }
    bool try_push_back(T&& value) noexcept {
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

    bool try_resize(std::size_t n) noexcept {
        if (n>maximum_count<T>()) return false;
        if (n<size_) {
            while (size_>n) { --size_; destroy(slot(size_)); }
            return true;
        }
        if (!ensure(n)) return false;
        while (size_<n) { default_at(address(bytes_,size_)); ++size_; }
        return true;
    }
    bool try_resize(std::size_t n,const T& value) noexcept {
        if (n<=size_) return try_resize(n);
        if (n>maximum_count<T>()) return false;
        owner staged;
        const std::size_t extra=n-size_;
        if (!staged.try_reserve(extra)) return false;
        for (std::size_t i=0;i<extra;++i) if (!staged.copy_tail(value)) return false;
        if (!ensure(n)) return false;
        publish_insert(size_,staged); return true;
    }

    bool try_copy_from(const owner& source) noexcept {
        if (this==&source) return true;
        owner staged;
        if (!staged.try_reserve(source.size_)) return false;
        for (std::size_t i=0;i<source.size_;++i)
            if (!staged.copy_tail(*source.slot(i))) return false;
        swap(staged); return true;
    }
    bool try_assign(std::size_t n,const T& value) noexcept {
        owner staged;
        if (!staged.try_reserve(n)) return false;
        for (std::size_t i=0;i<n;++i) if (!staged.copy_tail(value)) return false;
        swap(staged); return true;
    }
    template<class Input>
    bool try_assign(Input first,Input last) noexcept {
        owner staged;
        if (!staged.build_range(first,last)) return false;
        swap(staged); return true;
    }

    bool try_insert(std::size_t at,const T& value) noexcept {
        if (at>size_ || size_==maximum_count<T>()) return false;
        T staged{};
        if (!copy_value(staged,value) || !ensure(size_+1)) return false;
        shift_right(at,1); move_at(address(bytes_,at),staged); ++size_; return true;
    }
    bool try_insert(std::size_t at,T&& value) noexcept {
        if (at>size_ || size_==maximum_count<T>()) return false;
        std::size_t alias=0;
        bool same=false;
        const T* pointer=__builtin_addressof(value);
        for (std::size_t i=0;i<size_;++i)
            if (pointer==slot(i)) { alias=i; same=true; break; }
        if (!ensure(size_+1)) return false;
        T staged(cx::rt::move(same ? *slot(alias) : value));
        shift_right(at,1); move_at(address(bytes_,at),staged); ++size_; return true;
    }
    template<class Input>
    bool try_insert(std::size_t at,Input first,Input last) noexcept {
        std::size_t n=0;
        if (at>size_ || !range_count(first,last,n) || n>maximum_count<T>()-size_) return false;
        if (!n) return true;
        if (at==size_ && n<=cap_-size_) {
            // A failed fallible copy removes only the just-constructed
            // suffix; the old owner and source range are unchanged.
            const std::size_t old=size_;
            for (;first!=last;++first) if (!copy_tail(*first)) {
                while (size_>old) { --size_; destroy(slot(size_)); }
                return false;
            }
            return true;
        }
        owner staged;
        if (!staged.build_range(first,last) || !ensure(size_+n)) return false;
        publish_insert(at,staged); return true;
    }
    bool try_erase(std::size_t at,std::size_t n) noexcept {
        if (at>size_ || n>size_-at) return false;
        if (!n) return true;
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
template<> class allocator<string> : public cx::rt::finite_vector_detail::allocator_impl<string> {};
template<> class allocator<char*> : public cx::rt::finite_vector_detail::allocator_impl<char*> {};
template<> class allocator<size_t> : public cx::rt::finite_vector_detail::allocator_impl<size_t> {};
template<> class allocator<unsigned char> : public cx::rt::finite_vector_detail::allocator_impl<unsigned char> {};

template<class T,class Alloc=allocator<T>> class vector;
template<class T> class vector<T,allocator<T>> {
    static_assert(cx::rt::finite_vector_detail::supported<T>::value,
                  "unsupported selected finite Native vector element");
    cx::rt::finite_vector_detail::owner<T> storage_;
    static void require(bool valid) { if (!valid) __builtin_trap(); }
    size_t index(const T* position) const {
        size_t result=0; require(storage_.position(position,result)); return result;
    }
    T* at_position(size_t i) noexcept { return i ? data()+i : data(); }
public:
    using value_type=T; using allocator_type=allocator<T>; using size_type=size_t;
    using difference_type=ptrdiff_t; using reference=T&; using const_reference=const T&;
    using pointer=T*; using const_pointer=const T*; using iterator=T*; using const_iterator=const T*;
    vector() noexcept = default;
    explicit vector(size_type n) { resize(n); }
    vector(size_type n,const T& value) { assign(n,value); }
    vector(initializer_list<T> elements) { assign(elements); }
    template<class Input,class = cx::rt::enable_if_t<cx::rt::is_pointer<Input>::value>>
    vector(Input first,Input last) { assign(first,last); }
    vector(const vector& source) { require(storage_.try_copy_from(source.storage_)); }
    vector(vector&& source) noexcept : storage_(cx::rt::move(source.storage_)) {}
    vector& operator=(const vector& source) { require(storage_.try_copy_from(source.storage_)); return *this; }
    vector& operator=(vector&& source) noexcept { storage_=cx::rt::move(source.storage_); return *this; }
    vector& operator=(initializer_list<T> elements) { assign(elements); return *this; }

    size_type size() const noexcept { return storage_.size(); }
    size_type capacity() const noexcept { return storage_.capacity(); }
    size_type max_size() const noexcept { return cx::rt::finite_vector_detail::maximum_count<T>(); }
    bool empty() const noexcept { return size()==0; }
    pointer data() noexcept { return storage_.data(); }
    const_pointer data() const noexcept { return storage_.data(); }
    iterator begin() noexcept { return data(); }
    const_iterator begin() const noexcept { return data(); }
    iterator end() noexcept { return at_position(size()); }
    const_iterator end() const noexcept { return size() ? data()+size() : data(); }
    const_iterator cbegin() const noexcept { return begin(); }
    const_iterator cend() const noexcept { return end(); }
    reference operator[](size_type i) { require(i<size()); return storage_.at(i); }
    const_reference operator[](size_type i) const { require(i<size()); return storage_.at(i); }
    reference at(size_type i) { return (*this)[i]; }
    const_reference at(size_type i) const { return (*this)[i]; }
    reference front() { return at(0); }
    const_reference front() const { return at(0); }
    reference back() { require(!empty()); return at(size()-1); }
    const_reference back() const { require(!empty()); return at(size()-1); }
    void reserve(size_type n) { require(storage_.try_reserve(n)); }
    void resize(size_type n) { require(storage_.try_resize(n)); }
    void resize(size_type n,const T& value) { require(storage_.try_resize(n,value)); }
    void clear() noexcept { storage_.clear(); }
    void push_back(const T& value) { require(storage_.try_push_back(value)); }
    void push_back(T&& value) { require(storage_.try_push_back(cx::rt::move(value))); }
    void pop_back() { require(!empty()); require(storage_.try_erase(size()-1,1)); }
    void assign(size_type n,const T& value) { require(storage_.try_assign(n,value)); }
    // The real compiler-created const backing array lives through this
    // call. Copy it transactionally through the same checked range owner;
    // never retain the descriptor or borrow its element storage.
    void assign(initializer_list<T> elements) {
        require(storage_.try_assign(elements.begin(),elements.end()));
    }
    template<class Input,class = cx::rt::enable_if_t<cx::rt::is_pointer<Input>::value>>
    void assign(Input first,Input last) { require(storage_.try_assign(first,last)); }
    iterator insert(const_iterator position,const T& value) {
        const size_type i=index(position); require(storage_.try_insert(i,value)); return at_position(i);
    }
    iterator insert(const_iterator position,T&& value) {
        const size_type i=index(position); require(storage_.try_insert(i,cx::rt::move(value))); return at_position(i);
    }
    template<class Input,class = cx::rt::enable_if_t<cx::rt::is_pointer<Input>::value>>
    iterator insert(const_iterator position,Input first,Input last) {
        const size_type i=index(position); require(storage_.try_insert(i,first,last)); return at_position(i);
    }
    iterator erase(const_iterator position) {
        const size_type i=index(position); require(storage_.try_erase(i,1)); return at_position(i);
    }
    iterator erase(const_iterator first,const_iterator last) {
        const size_type a=index(first),b=index(last);
        require(b>=a && storage_.try_erase(a,b-a)); return at_position(a);
    }
    void swap(vector& other) noexcept { storage_.swap(other.storage_); }
    allocator_type get_allocator() const noexcept { return {}; }
};

} // namespace std
