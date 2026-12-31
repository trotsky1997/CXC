// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/owned_char_storage.hpp>
#include <cx/native_char_traits.hpp>
#include <cx/native_string_view.hpp>
#include <cx/native_allocator.hpp>
#include <cx/native_decimal_tail.hpp>
#include <cx/decimal_representation.hpp>
#include <cx/native_floating_classification.hpp>
#if __cplusplus >= 202002L && !__STDC_HOSTED__ && __has_include(<cx/native_compare.hpp>)
#include <cx/native_compare.hpp>
#endif

// Finite runtime-only char specialization for the explicitly selected
// Native freestanding SDK, not a complete or throwing/constexpr ISO
// standard string implementation. Generic character/allocator forms
// remain undefined. The existing generic cx/string.hpp path is separate.
namespace cx::rt {
struct native_char_string_access;
[[noreturn]] inline void native_char_allocation_failure() {
#if defined(__cpp_exceptions)
    throw std::bad_alloc();
#else
    __builtin_trap();
#endif
}
}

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
    explicit basic_string(string_view view,const allocator_type& allocator = allocator_type())
        : basic_string(view.data(),view.size(),allocator) {}
    operator string_view() const noexcept { return string_view(data(),size()); }
    explicit basic_string(const allocator_type&) noexcept : basic_string() {}
    basic_string(const char* text,size_type count,const allocator_type& = allocator_type())
        : basic_string() { assign(text,count); }
    basic_string(const char* text,const allocator_type& = allocator_type())
        : basic_string(text,checked_length(text)) {}
    basic_string(nullptr_t) = delete;
    // The dereference and increment expressions exclude integral count/fill.
    // Read an input iterator once. Never measure a shared stream in advance.
    template<class Input,class = cx::rt::void_t<decltype(*cx::rt::declval<Input&>()),
                                                 decltype(++cx::rt::declval<Input&>())>>
    basic_string(Input first,Input last,const allocator_type& = allocator_type())
        : basic_string() {
        for(;first!=last;++first)push_back(static_cast<char>(*first));
    }
    basic_string(size_type count,char fill,const allocator_type& = allocator_type())
        : basic_string() { resize(count,fill); }
    basic_string(const basic_string& other) : basic_string() {
        if(!storage_.try_assign_from(other.storage_))cx::rt::native_char_allocation_failure();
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
        if(!storage_.try_assign_from(other.storage_))cx::rt::native_char_allocation_failure(); return *this;
    }
    basic_string& operator=(basic_string&& other) noexcept {
        storage_ = cx::rt::move(other.storage_); return *this;
    }
    basic_string& operator=(const char* text) { return assign(text,checked_length(text)); }
    // A view-like source can also offer conversion to an owning string.
    // Deduce the source before conversion and use its view exactly once.
    // C strings keep their dedicated overload and NUL-terminated semantics.
    template<class View>
    requires (__is_convertible(const View&,string_view) && !__is_convertible(const View&,const char*))
    basic_string& operator=(const View& text) { return assign(string_view(text)); }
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

    bool starts_with(string_view prefix) const noexcept {
        return string_view(data(),size()).starts_with(prefix);
    }
    bool ends_with(char suffix) const noexcept {
        return !empty() && data()[size()-1]==suffix;
    }
    bool ends_with(string_view suffix) const noexcept {
        return string_view(data(),size()).ends_with(suffix);
    }
    bool ends_with(const char* suffix) const {
        return ends_with(string_view(suffix));
    }
#if __cplusplus > 202002L
    bool contains(char c) const noexcept { return find(c)!=npos; }
    bool contains(string_view needle) const noexcept {
        return find(needle.data(),0,needle.size())!=npos;
    }
    bool contains(const char* needle) const { return find(needle)!=npos; }
#endif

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
    basic_string& assign(string_view text) { return assign(text.data(),text.size()); }
    basic_string& assign(const basic_string& text,size_type position,size_type count=npos) {
        const size_type n=text.slice(position,count);
        return assign(text.data()+position,n);
    }
    template<class Input,class = cx::rt::void_t<decltype(*cx::rt::declval<Input&>()),
                                                 decltype(++cx::rt::declval<Input&>())>>
    basic_string& assign(Input first,Input last) {
        // Read the old owner before publishing in case this is its own subrange.
        basic_string candidate(first,last);
        swap(candidate);
        return *this;
    }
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
    basic_string& append(string_view text) { return append(text.data(),text.size()); }
    template<class P> requires (cx::rt::is_same<P,char*>::value || cx::rt::is_same<P,const char*>::value)
    basic_string& append(P first,P last) {
        if(first==last)return *this;
        return append(first,static_cast<size_type>(last-first));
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
    basic_string& operator+=(string_view text) { return append(text); }
    basic_string& operator+=(char value) { push_back(value); return *this; }

    // Finite selected owner contract: invalid position/length traps
    // as for the existing counted owner operations, not full standard
    // out_of_range/length_error. A real allocation refusal throws.
    basic_string& replace(size_type position,size_type count,const char* source,size_type length) {
        return replace(position,count,basic_string(source,length));
    }
    template<class View>
    requires (__is_convertible(const View&,string_view) && !__is_convertible(const View&,const char*))
    basic_string& replace(size_type position,size_type count,const View& source) {
        const string_view view(source);
        return replace(position,count,view.data(),view.size());
    }
    basic_string& replace(size_type position,size_type count,const basic_string& replacement) {
        const size_type removed=slice(position,count);
        require(replacement.size()<=max_size()-(size()-removed));
        if(!storage_.try_replace_from(position,removed,replacement.storage_))cx::rt::native_char_allocation_failure();
        return *this;
    }

    // Reuse the checked, overlap-safe owner splice. An empty replacement
    // always fits the current capacity, even for a moved-from owner.
    basic_string& erase(size_type position=0,size_type count=npos) {
        return replace(position,count,basic_string{});
    }
    iterator erase(const_iterator first,const_iterator last) {
        const auto offset=static_cast<size_type>(first-cbegin());
        const auto length=static_cast<size_type>(last-first);
        require(offset<=size() && length<=size()-offset);
        erase(offset,length);
        return begin()+offset;
    }
    iterator erase(const_iterator at) { return erase(at,at+1); }
    iterator insert(const_iterator at,char value) {
        const auto offset=static_cast<size_type>(at-cbegin());
        insert(offset,&value,1);
        return begin()+offset;
    }
    basic_string& insert(size_type position,const basic_string& text) {
        return replace(position,0,text);
    }
    basic_string& insert(size_type position,const char* text,size_type count) {
        require(position<=size() && count<=max_size()-size() && (text || !count));
        // A borrowed subrange can straddle the insertion point. Take its
        // value before shifting any bytes, including when capacity suffices.
        basic_string saved;
        if(!saved.storage_.try_assign(text,count))cx::rt::native_char_allocation_failure();
        return insert(position,saved);
    }
    basic_string& insert(size_type position,const char* text) {
        return insert(position,text,checked_length(text));
    }
    basic_string& insert(size_type position,size_type count,char value) {
        require(position<=size() && count<=max_size()-size());
        return insert(position,basic_string(count,value));
    }

    basic_string substr(size_type position=0,size_type count=npos) const {
        const size_type n = slice(position,count);
        return basic_string(data()+position,n);
    }

    int compare(const basic_string& other) const {
        return compare_ranges(data(),size(),other.data(),other.size());
    }
    int compare(string_view other) const noexcept {
        return string_view(data(),size()).compare(other);
    }
    int compare(size_type position,size_type count,string_view other) const {
        return string_view(data(),size()).compare(position,count,other);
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
    size_type find(string_view needle,size_type position=0) const noexcept {
        return string_view(data(),size()).find(needle,position);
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
    size_type rfind(string_view needle,size_type position=npos) const noexcept {
        return string_view(data(),size()).rfind(needle,position);
    }
    size_type rfind(char value,size_type position=npos) const {
        return rfind(&value,position,1);
    }

    size_type find_first_of(string_view set,size_type position=0) const noexcept {
        return string_view(data(),size()).find_first_of(set,position);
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
    size_type find_first_not_of(char value,size_type position=0) const noexcept {
        for(size_type i=position;i<size();++i)
            if(!traits_type::eq(data()[i],value))return i;
        return npos;
    }
    size_type find_first_not_of(string_view set,size_type position=0) const noexcept {
        return string_view(data(),size()).find_first_not_of(set,position);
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

    size_type find_last_of(string_view set,size_type position=npos) const noexcept {
        return string_view(data(),size()).find_last_of(set,position);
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
    size_type find_last_not_of(string_view set,size_type position=npos) const noexcept {
        return string_view(data(),size()).find_last_not_of(set,position);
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
// Deduce the string specialization from both operands. A foreign type
// convertible to string can have its own comparisons and conversions
// from string. Those comparisons must not compete with a converted
// string here. Other character specializations own their operators.
template<class C, class Tr, class A>
requires __is_same(basic_string<C,Tr,A>,string)
inline bool operator==(const basic_string<C,Tr,A>& a,const basic_string<C,Tr,A>& b) { return a.compare(b)==0; }
template<class C, class Tr, class A>
requires __is_same(basic_string<C,Tr,A>,string)
inline bool operator==(const basic_string<C,Tr,A>& a,const C* b) { return a.compare(b)==0; }
template<class C, class Tr, class A>
requires __is_same(basic_string<C,Tr,A>,string)
inline bool operator==(const C* a,const basic_string<C,Tr,A>& b) { return b.compare(a)==0; }
template<class C, class Tr, class A>
requires __is_same(basic_string<C,Tr,A>,string)
inline bool operator!=(const basic_string<C,Tr,A>& a,const basic_string<C,Tr,A>& b) { return !(a==b); }
template<class C, class Tr, class A>
requires __is_same(basic_string<C,Tr,A>,string)
inline bool operator!=(const basic_string<C,Tr,A>& a,const C* b) { return !(a==b); }
template<class C, class Tr, class A>
requires __is_same(basic_string<C,Tr,A>,string)
inline bool operator!=(const C* a,const basic_string<C,Tr,A>& b) { return !(a==b); }
inline bool operator<(const string& a,const string& b) { return a.compare(b)<0; }
#if __cplusplus >= 202002L && !__STDC_HOSTED__ && __has_include(<cx/native_compare.hpp>)
inline strong_ordering operator<=>(const string& a,const string& b) noexcept {
    const int order=a.compare(b);
    return order<0 ? strong_ordering::less : order>0 ? strong_ordering::greater : strong_ordering::equal;
}
#endif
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
        if(!result.storage_.try_assign(digits+first,21-first))cx::rt::native_char_allocation_failure();
        return result;
    }
    static std::string from_signed_decimal(long long value) {
        const bool negative=value<0;
        const auto bits=static_cast<unsigned long long>(value);
        return from_decimal(negative?0ULL-bits:bits,negative);
    }
    template<class Body=cx::detail::fp::representation,class T> static std::string from_floating(T value) {
        // C++23 and earlier use the default %f precision. C++26 and
        // later use the shortest round-trip spelling of the source
        // type. In particular, do not promote binary32 to binary64.
#if __cplusplus > 202302L
        const Body body(value);
#else
        const Body body(value,cx::detail::fp::decimal_style::fixed,6);
#endif
        const std::size_t count=body.length()+body.negative;
        std::string result(count,'\0');
        char* next=result.data();
        if(body.negative)*next++='-';
        auto copy=[&](std::string_view piece) {
            for(char byte:piece)*next++=byte;
        };
        body.emit(copy);
        return result;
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
// Selected integer, binary32, binary64 and x87 overloads in the C locale.
inline string to_string(int value) { return cx::rt::native_char_string_access::from_signed_decimal(value); }
inline string to_string(unsigned int value) { return cx::rt::native_char_string_access::from_decimal(value,false); }
inline string to_string(long value) { return cx::rt::native_char_string_access::from_signed_decimal(value); }
inline string to_string(unsigned long value) { return cx::rt::native_char_string_access::from_decimal(value,false); }
inline string to_string(long long value) { return cx::rt::native_char_string_access::from_signed_decimal(value); }
inline string to_string(unsigned long long value) { return cx::rt::native_char_string_access::from_decimal(value,false); }
inline string to_string(float value) { return cx::rt::native_char_string_access::from_floating(value); }
inline string to_string(double value) { return cx::rt::native_char_string_access::from_floating(value); }
inline string to_string(long double value) {
    return cx::rt::native_char_string_access::from_floating<cx::detail::fp::extended_representation>(
        cx::rt::native_float_detail::bits(value));
}
}

#include <cx/native_code_unit_string.hpp>

#if defined(__cpp_exceptions)
#include <cstdlib>
#include <cx/errno.hpp>
#include <cx/native_stdexcept_abi.hpp>

namespace cx::rt::native_string_number_detail {
// The selected strto providers own all tokenization, base detection,
// signed limits and rounding. Do not publish a position on failure.
template<class Result, class Parser, class... Args>
Result parse(const char* name, const std::string& input, std::size_t* position,
             Parser parser, Args... args) {
    const char* start = input.c_str();
    char* end = nullptr;
    int* slot = cx_errno_location();
    const int saved = *slot;
    *slot = 0;
    const auto value = parser(start, &end, args...);
    const int error = *slot;
    if (!error) *slot = saved;
    if (end == start) throw std::invalid_argument(name);
    if (error == CX_ERANGE) throw std::out_of_range(name);
    if constexpr (is_same<Result,int>::value) {
        if (value < -__INT_MAX__ - 1L || value > __INT_MAX__) throw std::out_of_range(name);
    }
    if (position) *position = static_cast<std::size_t>(end - start);
    return static_cast<Result>(value);
}
}

namespace std {
inline int stoi(const string& s, size_t* pos = nullptr, int base = 10) {
    return cx::rt::native_string_number_detail::parse<int>("stoi", s, pos, strtol, base);
}
inline long stol(const string& s, size_t* pos = nullptr, int base = 10) {
    return cx::rt::native_string_number_detail::parse<long>("stol", s, pos, strtol, base);
}
inline long long stoll(const string& s, size_t* pos = nullptr, int base = 10) {
    return cx::rt::native_string_number_detail::parse<long long>("stoll", s, pos, strtoll, base);
}
inline unsigned long stoul(const string& s, size_t* pos = nullptr, int base = 10) {
    return cx::rt::native_string_number_detail::parse<unsigned long>("stoul", s, pos, strtoul, base);
}
inline unsigned long long stoull(const string& s, size_t* pos = nullptr, int base = 10) {
    return cx::rt::native_string_number_detail::parse<unsigned long long>("stoull", s, pos, strtoull, base);
}
inline float stof(const string& s, size_t* pos = nullptr) {
    return cx::rt::native_string_number_detail::parse<float>("stof", s, pos, strtof);
}
inline double stod(const string& s, size_t* pos = nullptr) {
    return cx::rt::native_string_number_detail::parse<double>("stod", s, pos, strtod);
}
#if defined(__linux__) && defined(__x86_64__) && __LDBL_MANT_DIG__ == 64 && __LDBL_MAX_EXP__ == 16384
inline long double stold(const string& s, size_t* pos = nullptr) {
    return cx::rt::native_string_number_detail::parse<long double>("stold", s, pos, strtold);
}
#endif
}
#endif
