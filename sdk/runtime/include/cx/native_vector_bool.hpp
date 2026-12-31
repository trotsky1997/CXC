// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native bit vector requires -ffreestanding"
#endif
#include <cstddef>
#include <cstdlib>
#include <initializer_list>
#include <stdexcept>
#include <cx/native_allocator.hpp>
#include <cx/iterator_core.hpp>

// Included after the actual vector primary declaration. A separate packed
// owner for the exact selected standard allocator, not bool objects in a
// contiguous generic vector and not a full standard-library implementation.
// Proxy and iterator validity follows ordinary container invalidation rules;
// no raw pointer, concurrency, arbitrary allocator or Strict lifetime claim.
namespace std {
template<> class vector<bool,allocator<bool>> {
    using byte=unsigned char;
public:
    using value_type=bool;
    using allocator_type=allocator<bool>;
    using size_type=size_t;
    using difference_type=ptrdiff_t;
    using const_reference=bool;
    using pointer=void;
    using const_pointer=void;
private:
    byte* bytes_=nullptr;
    size_type size_=0;
    size_type capacity_=0;

    static constexpr size_type limit() noexcept {
        return static_cast<size_type>(__PTRDIFF_MAX__);
    }
    static constexpr size_type byte_count(size_type bits) noexcept {
        // Avoid adding seven to an unchecked bit count.
        return bits/8 + (bits%8!=0);
    }
    static constexpr size_type rounded_capacity(size_type bytes) noexcept {
        // The final partial byte may exceed the signed distance limit
        // by one bit; no signed/unsigned multiplication overflow.
        return bytes==byte_count(limit()) ? limit() : bytes*8;
    }
    static void require(bool ok) noexcept { if(!ok)__builtin_trap(); }
    static void check_length(size_type n) {
        if(n>limit())throw length_error("selected bit vector capacity exceeds max_size");
    }
    static void require_storage(bool ok) { if(!ok)throw bad_alloc(); }
    static constexpr byte mask(size_type bit) noexcept {
        return static_cast<byte>(1u<<(bit%8));
    }
    static bool load_bit(const byte* bytes,size_type bit) noexcept {
        return (bytes[bit/8]&mask(bit))!=0;
    }
    static void store_bit(byte* bytes,size_type bit,bool value) noexcept {
        byte& target=bytes[bit/8];
        const unsigned current=target;
        const unsigned selected=mask(bit);
        target=static_cast<byte>(value ? current|selected : current&~selected);
    }
    void fill_bits(size_type first,size_type last,bool value) noexcept {
        // All bytes have already been initialized. Preserve its other
        // live neighbors at unaligned boundaries; fill full bytes.
        while(first<last && first%8) { store_bit(bytes_,first,value);++first; }
        const byte whole=value?static_cast<byte>(255):static_cast<byte>(0);
        while(last-first>=8) { bytes_[first/8]=whole;first+=8; }
        while(first<last) { store_bit(bytes_,first,value);++first; }
    }
    bool replace_storage(size_type requested,const byte* input,size_type live_bytes) noexcept {
        if(!requested || requested>limit())return false;
        const size_type count=byte_count(requested);
        require(live_bytes<=count && (!live_bytes || input));
        byte* next=static_cast<byte*>(std::malloc(count));
        if(!next)return false;
        // Stage actual initialized byte storage; no bool object pointer,
        // no reading uninitialized tail or publishing before allocation.
        size_type i=0;
        for(;i<live_bytes;++i)next[i]=input[i];
        for(;i<count;++i)next[i]=0;
        std::free(bytes_);
        bytes_=next;
        capacity_=rounded_capacity(count);
        return true;
    }
    bool try_reserve(size_type requested) noexcept {
        if(requested>limit())return false;
        if(requested<=capacity_)return true;
        return replace_storage(requested,bytes_,byte_count(size_));
    }
    bool ensure(size_type required) noexcept {
        if(required>limit())return false;
        if(required<=capacity_)return true;
        size_type next=capacity_?capacity_:8;
        while(next<required) {
            if(next>limit()/2) { next=limit();break; }
            next*=2;
        }
        return try_reserve(next);
    }
    bool try_copy_from(const vector& source) noexcept {
        if(this==&source)return true;
        const size_type count=byte_count(source.size_);
        if(source.size_>capacity_) {
            if(!replace_storage(source.size_,source.bytes_,count))return false;
        } else {
            for(size_type i=0;i<count;++i)bytes_[i]=source.bytes_[i];
            // Source partial-byte tail is zero. Clear any old remaining
            // live bits so later default growth never observes stale bits.
            if(source.size_<size_)fill_bits(source.size_,size_,false);
        }
        size_=source.size_;
        return true;
    }
    void take(vector& source) noexcept {
        bytes_=source.bytes_;
        size_=source.size_;
        capacity_=source.capacity_;
        source.bytes_=nullptr;
        source.size_=0;
        source.capacity_=0;
    }

public:
    class reference {
        byte* byte_;
        byte mask_;
        constexpr reference(byte* address,byte selected) noexcept:byte_(address),mask_(selected){}
        friend class vector;
    public:
        constexpr reference(const reference&) noexcept=default;
        constexpr operator bool() const noexcept { return (*byte_&mask_)!=0; }
        constexpr reference& operator=(bool value) noexcept {
            const unsigned current=*byte_;
            const unsigned selected=mask_;
            *byte_=static_cast<byte>(value?current|selected:current&~selected);
            return *this;
        }
        constexpr reference& operator=(const reference& other) noexcept {
            return *this=static_cast<bool>(other);
        }
        // C++23 proxy assignment through a const proxy still writes the
        // represented bit, not the proxy's identity.
        constexpr const reference& operator=(bool value) const noexcept {
            const unsigned current=*byte_;
            const unsigned selected=mask_;
            *byte_=static_cast<byte>(value?current|selected:current&~selected);
            return *this;
        }
        constexpr void flip() noexcept { *byte_=static_cast<byte>(*byte_^mask_); }
    };
private:
    static reference ref_at(byte* base,size_type index) noexcept {
        require(base!=nullptr);
        return reference(base+index/8,mask(index));
    }
public:
    class const_iterator;
    class iterator {
        byte* base_=nullptr;
        size_type bit_=0;
        constexpr iterator(byte* base,size_type bit) noexcept:base_(base),bit_(bit){}
        friend class vector;
        friend class const_iterator;
    public:
        using value_type=bool;
        using difference_type=ptrdiff_t;
        using pointer=void;
        using reference=vector::reference;
        using iterator_category=cx::rt::forward_iterator_tag;
        constexpr iterator() noexcept=default;
        reference operator*() const noexcept { return vector::ref_at(base_,bit_); }
        iterator& operator++() noexcept { vector::require(bit_<vector::limit());++bit_;return *this; }
        iterator operator++(int) noexcept { iterator old=*this;++*this;return old; }
        friend bool operator==(const iterator& a,const iterator& b) noexcept {
            return a.base_==b.base_ && a.bit_==b.bit_;
        }
        friend bool operator!=(const iterator& a,const iterator& b) noexcept { return !(a==b); }
    };
    class const_iterator {
        const byte* base_=nullptr;
        size_type bit_=0;
        constexpr const_iterator(const byte* base,size_type bit) noexcept:base_(base),bit_(bit){}
        friend class vector;
    public:
        using value_type=bool;
        using difference_type=ptrdiff_t;
        using pointer=void;
        using reference=bool;
        using iterator_category=cx::rt::forward_iterator_tag;
        constexpr const_iterator() noexcept=default;
        constexpr const_iterator(const iterator& other) noexcept:base_(other.base_),bit_(other.bit_){}
        bool operator*() const noexcept { vector::require(base_!=nullptr);return vector::load_bit(base_,bit_); }
        const_iterator& operator++() noexcept { vector::require(bit_<vector::limit());++bit_;return *this; }
        const_iterator operator++(int) noexcept { const_iterator old=*this;++*this;return old; }
        friend bool operator==(const const_iterator& a,const const_iterator& b) noexcept {
            return a.base_==b.base_ && a.bit_==b.bit_;
        }
        friend bool operator!=(const const_iterator& a,const const_iterator& b) noexcept { return !(a==b); }
    };

    vector() noexcept=default;
    explicit vector(size_type n) { assign(n,false); }
    vector(size_type n,const bool& value) { assign(n,value); }
    vector(initializer_list<bool> elements) { assign(elements); }
    vector(const vector& source) { require_storage(try_copy_from(source)); }
    vector(vector&& source) noexcept { take(source); }
    ~vector() noexcept { std::free(bytes_); }
    vector& operator=(const vector& source) { require_storage(try_copy_from(source));return *this; }
    vector& operator=(vector&& source) noexcept {
        if(this!=&source) { std::free(bytes_);take(source); }
        return *this;
    }
    vector& operator=(initializer_list<bool> elements) { assign(elements);return *this; }
    allocator_type get_allocator() const noexcept { return allocator_type{}; }

    size_type size() const noexcept { return size_; }
    size_type capacity() const noexcept { return capacity_; }
    size_type max_size() const noexcept { return limit(); }
    bool empty() const noexcept { return size_==0; }
    iterator begin() noexcept { return iterator(bytes_,0); }
    iterator end() noexcept { return iterator(bytes_,size_); }
    const_iterator begin() const noexcept { return const_iterator(bytes_,0); }
    const_iterator end() const noexcept { return const_iterator(bytes_,size_); }
    const_iterator cbegin() const noexcept { return begin(); }
    const_iterator cend() const noexcept { return end(); }

    reference operator[](size_type i) { require(i<size_);return ref_at(bytes_,i); }
    const_reference operator[](size_type i) const { require(i<size_);return load_bit(bytes_,i); }
    reference at(size_type i) {
        if(i>=size_)throw out_of_range("selected bit vector index exceeds size");
        return ref_at(bytes_,i);
    }
    const_reference at(size_type i) const {
        if(i>=size_)throw out_of_range("selected bit vector index exceeds size");
        return load_bit(bytes_,i);
    }
    reference front() { return (*this)[0]; }
    const_reference front() const { return (*this)[0]; }
    reference back() { require(size_!=0);return (*this)[size_-1]; }
    const_reference back() const { require(size_!=0);return (*this)[size_-1]; }

    void reserve(size_type n) { check_length(n);require_storage(try_reserve(n)); }
    void resize(size_type n,bool value=false) {
        check_length(n);
        if(n>size_) { require_storage(ensure(n));fill_bits(size_,n,value); }
        else if(n<size_)fill_bits(n,size_,false);
        size_=n;
    }
    void clear() noexcept { fill_bits(0,size_,false);size_=0; }
    void push_back(const bool& value) {
        const bool selected=value;
        if(size_==limit())throw length_error("selected bit vector capacity exceeds max_size");
        require_storage(ensure(size_+1));
        store_bit(bytes_,size_,selected);++size_;
    }
    void pop_back() { require(size_!=0);--size_;store_bit(bytes_,size_,false); }
    void assign(size_type n,const bool& value) {
        const bool selected=value;
        check_length(n);
        if(n>capacity_)require_storage(replace_storage(n,nullptr,0));
        fill_bits(0,n,selected);
        if(n<size_)fill_bits(n,size_,false);
        size_=n;
    }
    void assign(initializer_list<bool> elements) {
        const size_type n=elements.size();check_length(n);
        // The actual initializer_list owns a separate Boolean backing
        // array through this call; packed storage cannot alias it.
        if(n>capacity_)require_storage(replace_storage(n,nullptr,0));
        size_type i=0;
        for(bool value:elements) { store_bit(bytes_,i,value);++i; }
        if(n<size_)fill_bits(n,size_,false);
        size_=n;
    }
    void swap(vector& other) noexcept {
        byte* bytes=bytes_;bytes_=other.bytes_;other.bytes_=bytes;
        size_type size=size_;size_=other.size_;other.size_=size;
        size_type capacity=capacity_;capacity_=other.capacity_;other.capacity_=capacity;
    }
    // No public data()/arrow/contiguous Boolean pointer. Positional and
    // arbitrary range insert/erase, reverse/random-access iterator and
    // custom allocator operations remain outside this selected subset.
};
// Padding and capacity are not part of the sequence of Boolean values.
inline bool operator==(const vector<bool,allocator<bool>>& left,
                       const vector<bool,allocator<bool>>& right) {
    if (left.size()!=right.size()) return false;
    for (size_t i=0;i<left.size();++i)
        if (left[i]!=right[i]) return false;
    return true;
}
} // namespace std
