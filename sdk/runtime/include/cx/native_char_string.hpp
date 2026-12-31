// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/owned_char_storage.hpp>
#include <cx/native_char_traits.hpp>
#include <cx/native_allocator.hpp>
#include <cx/native_decimal_tail.hpp>

// Finite runtime-only char specialization for the explicitly selected
// Native freestanding SDK, not a complete or throwing/constexpr ISO
// standard string implementation. Generic character/allocator forms
// remain undefined. The existing generic cx/string.hpp path is separate.
namespace cx::rt { struct native_char_string_access; }

namespace std {

template<class Char,class Traits=char_traits<Char>,class Allocator=allocator<Char>>
class basic_string;

template<> class basic_string<char,char_traits<char>,allocator<char>> {
public:
    using traits_type = char_traits<char>;
    using allocator_type = allocator<char>;
    using value_type = char;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using reference = char&;
    using const_reference = const char&;
    using pointer = char*;
    using const_pointer = const char*;
    using iterator = char*;
    using const_iterator = const char*;
    static constexpr size_type npos = static_cast<size_type>(-1);

private:
    friend struct cx::rt::native_char_string_access;
    // The actual Native allocator has a PTRDIFF_MAX guard and needs
    // allocation metadata and a NUL. This is a finite conservative cap.
    static constexpr size_type native_limit = static_cast<size_type>(__PTRDIFF_MAX__) - 64;
    cx::rt::owned_char_storage storage_;
    static void require(bool valid) { if (!valid) __builtin_trap(); }
    static size_type checked_length(const char* text) {
        require(text != nullptr);
        return traits_type::length(text);
    }
    size_type slice(size_type position,size_type count) const {
        require(position <= size());
        const size_type available = size()-position;
        return count < available ? count : available;
    }
    // Exact byte-set reverse search shared by the two actual reverse
    // membership operations. Clamp position only after the empty check;
    // no size()-1 or descending index wrap. Counted sets may include NUL
    // and every high byte; no temporary allocation or string_view shim.
    size_type find_last_matching_set(const char* set,size_type position,
                                     size_type count,bool complement) const noexcept {
        require(set || !count);
        if(empty() || (!count && !complement))return npos;
        size_type i=position<size()?position:size()-1;
        if(!count)return i; // complement of empty set
        for(;;) {
            const bool member=traits_type::find(set,count,data()[i])!=nullptr;
            if(member!=complement)return i;
            if(!i)break;
            --i;
        }
        return npos;
    }
    static int compare_ranges(const char* left,size_type a,const char* right,size_type b) {
        const size_type count = a < b ? a : b;
        const int sign = traits_type::compare(left,right,count);
        if (sign) return sign;
        return a < b ? -1 : a > b ? 1 : 0;
    }

public:
    basic_string() noexcept : storage_(native_limit) {}
    explicit basic_string(const allocator_type&) noexcept : basic_string() {}
    basic_string(const char* text,size_type count,const allocator_type& = allocator_type())
        : basic_string() { assign(text,count); }
    basic_string(const char* text,const allocator_type& = allocator_type())
        : basic_string(text,checked_length(text)) {}
    basic_string(nullptr_t) = delete;
    basic_string(size_type count,char fill,const allocator_type& = allocator_type())
        : basic_string() { resize(count,fill); }
    basic_string(const basic_string& other) : basic_string() {
        if(!storage_.try_assign_from(other.storage_))throw bad_alloc();
    }
    basic_string(basic_string&& other) noexcept : storage_(cx::rt::move(other.storage_)) {}
    basic_string(const basic_string& other,size_type position,size_type count=npos,
                 const allocator_type& = allocator_type())
        : basic_string() {
        // A checked position must be used even for an empty slice.
        const size_type n = other.slice(position,count);
        assign(other.data()+position,n);
    }
    basic_string& operator=(const basic_string& other) {
        if(!storage_.try_assign_from(other.storage_))throw bad_alloc(); return *this;
    }
    basic_string& operator=(basic_string&& other) noexcept {
        storage_ = cx::rt::move(other.storage_); return *this;
    }
    basic_string& operator=(const char* text) { return assign(text,checked_length(text)); }
    basic_string& operator=(char value) { return assign(1,value); }

    allocator_type get_allocator() const noexcept { return {}; }
    char* data() noexcept { return storage_.data(); }
    const char* data() const noexcept { return storage_.data(); }
    const char* c_str() const noexcept { return storage_.c_str(); }
    size_type size() const noexcept { return storage_.size(); }
    size_type length() const noexcept { return size(); }
    size_type capacity() const noexcept { return storage_.capacity(); }
    size_type max_size() const noexcept { return storage_.limit(); }
    bool empty() const noexcept { return storage_.empty(); }
    // The first byte is readable only for a nonempty owner. This
    // single-character predicate is counted and does not scan or borrow.
    bool starts_with(char prefix) const noexcept {
        return !empty() && data()[0] == prefix;
    }
    // The caller supplies a live NUL-terminated sequence. Compare
    // only the needed bytes, never scan past a mismatch or NUL,
    // and never read an owner byte outside its counted extent.
    bool starts_with(const char* prefix) const {
        require(prefix != nullptr);
        const size_type count = size();
        for(size_type i=0;i<count;++i) {
            const char wanted=prefix[i];
            if(wanted=='\0')return true;
            if(data()[i]!=wanted)return false;
        }
        return prefix[count]=='\0';
    }

    iterator begin() noexcept { return data(); }
    const_iterator begin() const noexcept { return data(); }
    iterator end() noexcept { return data()+size(); }
    const_iterator end() const noexcept { return data()+size(); }
    const_iterator cbegin() const noexcept { return begin(); }
    const_iterator cend() const noexcept { return end(); }
    reference operator[](size_type i) { require(i <= size()); return data()[i]; }
    const_reference operator[](size_type i) const { require(i <= size()); return data()[i]; }
    reference at(size_type i) { require(i < size()); return data()[i]; }
    const_reference at(size_type i) const { require(i < size()); return data()[i]; }
    reference front() { return at(0); }
    const_reference front() const { return at(0); }
    reference back() { require(!empty()); return data()[size()-1]; }
    const_reference back() const { require(!empty()); return data()[size()-1]; }

    void reserve(size_type n) { require(storage_.try_reserve(n)); }
    void resize(size_type n,char fill=char()) { require(storage_.try_resize(n,fill)); }
    void clear() noexcept { storage_.clear(); }
    void push_back(char value) { require(storage_.try_push_back(value)); }
    void pop_back() { require(!empty()); resize(size()-1); }
    void swap(basic_string& other) noexcept {
        if (this != &other) {
            cx::rt::owned_char_storage temporary(cx::rt::move(storage_));
            storage_ = cx::rt::move(other.storage_);
            other.storage_ = cx::rt::move(temporary);
        }
    }

    basic_string& assign(const char* text,size_type count) {
        require(storage_.try_assign(text,count)); return *this;
    }
    basic_string& assign(const char* text) { return assign(text,checked_length(text)); }
    basic_string& assign(const basic_string& text) { return *this=text; }
    basic_string& assign(size_type count,char fill) {
        // Construct a fresh bounded candidate rather than destroy the
        // current value before a potential allocation refusal.
        cx::rt::owned_char_storage candidate(native_limit);
        require(candidate.try_resize(count,fill));
        storage_ = cx::rt::move(candidate); return *this;
    }

    basic_string& append(const char* text,size_type count) {
        require(storage_.try_append(text,count)); return *this;
    }
    basic_string& append(const char* text) { return append(text,checked_length(text)); }
    basic_string& append(const basic_string& text) { return append(text.data(),text.size()); }
    basic_string& append(const basic_string& text,size_type position,size_type count=npos) {
        const size_type n = text.slice(position,count);
        return append(text.data()+position,n);
    }
    basic_string& append(size_type count,char fill) {
        require(count <= max_size()-size()); resize(size()+count,fill); return *this;
    }
    basic_string& operator+=(const basic_string& text) { return append(text); }
    basic_string& operator+=(const char* text) { return append(text); }
    basic_string& operator+=(char value) { push_back(value); return *this; }

    // Finite selected owner contract: invalid position/length traps
    // as for the existing counted owner operations, not full standard
    // out_of_range/length_error. A real allocation refusal throws.
    basic_string& replace(size_type position,size_type count,const basic_string& replacement) {
        const size_type removed=slice(position,count);
        require(replacement.size()<=max_size()-(size()-removed));
        if(!storage_.try_replace_from(position,removed,replacement.storage_))throw bad_alloc();
        return *this;
    }

    // Reuse the checked, overlap-safe owner splice. An empty replacement
    // always fits the current capacity, even for a moved-from owner.
    basic_string& erase(size_type position=0,size_type count=npos) {
        return replace(position,count,basic_string{});
    }
    basic_string& insert(size_type position,const basic_string& text) {
        return replace(position,0,text);
    }
    basic_string& insert(size_type position,const char* text,size_type count) {
        require(position<=size() && count<=max_size()-size() && (text || !count));
        // A borrowed subrange can straddle the insertion point. Take its
        // value before shifting any bytes, including when capacity suffices.
        basic_string saved;
        if(!saved.storage_.try_assign(text,count))throw bad_alloc();
        return insert(position,saved);
    }
    basic_string& insert(size_type position,const char* text) {
        return insert(position,text,checked_length(text));
    }

    basic_string substr(size_type position=0,size_type count=npos) const {
        const size_type n = slice(position,count);
        return basic_string(data()+position,n);
    }

    int compare(const basic_string& other) const {
        return compare_ranges(data(),size(),other.data(),other.size());
    }
    int compare(const char* other) const {
        return compare_ranges(data(),size(),other,checked_length(other));
    }
    int compare(size_type position,size_type count,const char* other,size_type other_count) const {
        const size_type n = slice(position,count);
        require(other || !other_count);
        return compare_ranges(data()+position,n,other,other_count);
    }
    int compare(size_type position,size_type count,const char* other) const {
        return compare(position,count,other,checked_length(other));
    }
    int compare(size_type position,size_type count,const basic_string& other) const {
        return compare(position,count,other.data(),other.size());
    }

    size_type find(const char* needle,size_type position,size_type count) const {
        require(needle || !count);
        if (position > size() || count > size()-position) return npos;
        if (!count) return position;
        for (size_type i=position;i<=size()-count;++i)
            if (!traits_type::compare(data()+i,needle,count)) return i;
        return npos;
    }
    size_type find(const char* needle,size_type position=0) const {
        return find(needle,position,checked_length(needle));
    }
    size_type find(const basic_string& needle,size_type position=0) const {
        return find(needle.data(),position,needle.size());
    }
    size_type find(char value,size_type position=0) const {
        if (position >= size()) return npos;
        const char* found = traits_type::find(data()+position,size()-position,value);
        return found ? static_cast<size_type>(found-data()) : npos;
    }

    size_type rfind(const char* needle,size_type position,size_type count) const {
        require(needle || !count);
        if (count > size()) return npos;
        const size_type last = size()-count;
        size_type i = position < last ? position : last;
        if (!count) return i;
        for (;;) {
            if (!traits_type::compare(data()+i,needle,count)) return i;
            if (!i) break;
            --i;
        }
        return npos;
    }
    size_type rfind(const char* needle,size_type position=npos) const {
        return rfind(needle,position,checked_length(needle));
    }
    size_type rfind(const basic_string& needle,size_type position=npos) const {
        return rfind(needle.data(),position,needle.size());
    }
    size_type rfind(char value,size_type position=npos) const {
        return rfind(&value,position,1);
    }

    size_type find_first_of(const char* set,size_type position,size_type count) const {
        require(set || !count);
        for (size_type i=position;i<size();++i)
            if (traits_type::find(set,count,data()[i])) return i;
        return npos;
    }
    size_type find_first_of(const char* set,size_type position=0) const {
        return find_first_of(set,position,checked_length(set));
    }
    size_type find_first_of(const basic_string& set,size_type position=0) const {
        return find_first_of(set.data(),position,set.size());
    }
    // A single counted char has exactly the same first-match semantics
    // as find(char,pos), including embedded NUL and positions beyond size.
    size_type find_first_of(char value,size_type position=0) const noexcept {
        return find(value,position);
    }
    size_type find_first_not_of(const char* set,size_type position,size_type count) const {
        require(set || !count);
        for (size_type i=position;i<size();++i)
            if (!traits_type::find(set,count,data()[i])) return i;
        return npos;
    }
    size_type find_first_not_of(const char* set,size_type position=0) const {
        return find_first_not_of(set,position,checked_length(set));
    }
    size_type find_first_not_of(const basic_string& set,size_type position=0) const {
        return find_first_not_of(set.data(),position,set.size());
    }

    size_type find_last_of(const char* set,size_type position,size_type count) const {
        return find_last_matching_set(set,position,count,false);
    }
    size_type find_last_of(const char* set,size_type position=npos) const {
        return find_last_of(set,position,checked_length(set));
    }
    size_type find_last_of(const basic_string& set,size_type position=npos) const noexcept {
        return find_last_matching_set(set.data(),position,set.size(),false);
    }
    size_type find_last_of(char value,size_type position=npos) const noexcept {
        return find_last_matching_set(&value,position,1,false);
    }
    size_type find_last_not_of(const char* set,size_type position,size_type count) const {
        return find_last_matching_set(set,position,count,true);
    }
    size_type find_last_not_of(const char* set,size_type position=npos) const {
        return find_last_not_of(set,position,checked_length(set));
    }
    size_type find_last_not_of(const basic_string& set,size_type position=npos) const noexcept {
        return find_last_matching_set(set.data(),position,set.size(),true);
    }
    size_type find_last_not_of(char value,size_type position=npos) const noexcept {
        return find_last_matching_set(&value,position,1,true);
    }
};

using string = basic_string<char>;
inline void swap(string& left,string& right) noexcept { left.swap(right); }
inline bool operator==(const string& a,const string& b) { return a.compare(b)==0; }
inline bool operator==(const string& a,const char* b) { return a.compare(b)==0; }
inline bool operator==(const char* a,const string& b) { return b.compare(a)==0; }
inline bool operator!=(const string& a,const string& b) { return !(a==b); }
inline bool operator!=(const string& a,const char* b) { return !(a==b); }
inline bool operator!=(const char* a,const string& b) { return !(a==b); }
inline bool operator<(const string& a,const string& b) { return a.compare(b)<0; }
inline bool operator<(const string& a,const char* b) { return a.compare(b)<0; }
inline bool operator<(const char* a,const string& b) { return b.compare(a)>0; }
inline bool operator>(const string& a,const string& b) { return b<a; }
inline bool operator<=(const string& a,const string& b) { return !(b<a); }
inline bool operator>=(const string& a,const string& b) { return !(a<b); }
inline string operator+(string a,const string& b) { a+=b; return a; }
inline string operator+(string a,const char* b) { a+=b; return a; }
inline string operator+(const char* a,const string& b) { string result(a); result+=b; return result; }
inline string operator+(string a,char b) { a+=b; return a; }
inline string operator+(char a,const string& b) { string result(1,a); result+=b; return result; }

} // namespace std

namespace cx::rt {
// Internal fallible clone for the actual finite owning vector. No public
// standard string behavior changes; the old destination stays live on
// allocation/capacity refusal.
struct native_char_string_access {
    static std::string from_decimal(unsigned long long magnitude,bool negative) {
        char digits[21];
        const unsigned first=native_decimal_tail(digits,magnitude,negative);
        std::string result;
        if(!result.storage_.try_assign(digits+first,21-first))throw std::bad_alloc();
        return result;
    }
    static std::string from_signed_decimal(long long value) {
        const bool negative=value<0;
        const auto bits=static_cast<unsigned long long>(value);
        return from_decimal(negative?0ULL-bits:bits,negative);
    }
    static bool try_copy(std::string& destination,const std::string& source) noexcept {
        return destination.storage_.try_assign_from(source.storage_);
    }
    static bool try_copy_c_string(std::string& destination,const char* source) noexcept {
        return source && destination.storage_.try_assign(source,char_traits_core::length(source));
    }
    // The selected system-error provider needs real fallible counted
    // assembly, not the public string append fail-stop path.
    static bool try_append_bytes(std::string& destination,const char* source,std::size_t count) noexcept {
        return destination.storage_.try_append(source,count);
    }
};
}

namespace std {
// Exact selected integer overloads. No floating/locale or constexpr promise.
inline string to_string(int value) { return cx::rt::native_char_string_access::from_signed_decimal(value); }
inline string to_string(unsigned int value) { return cx::rt::native_char_string_access::from_decimal(value,false); }
inline string to_string(long value) { return cx::rt::native_char_string_access::from_signed_decimal(value); }
inline string to_string(unsigned long value) { return cx::rt::native_char_string_access::from_decimal(value,false); }
inline string to_string(long long value) { return cx::rt::native_char_string_access::from_signed_decimal(value); }
inline string to_string(unsigned long long value) { return cx::rt::native_char_string_access::from_decimal(value,false); }
}
