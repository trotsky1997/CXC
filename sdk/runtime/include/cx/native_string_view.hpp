// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native string_view requires -ffreestanding"
#endif
#include <cstddef>
#include <cx/native_char_traits.hpp>

// Finite char-only non-owning view, not the complete standard facility.
// Pointer construction requires a caller-owned live readable extent or
// a valid NUL-terminated character sequence. No owning range conversion,
// allocation, wide character support or generic Traits implementation.
// The combined Native runtime, not the header-only component, supplies
// the real typed exception provider for a non-constant substr failure.
namespace cx::rt::native_exception_detail {
[[noreturn]] void throw_view_substr_out_of_range();
}
namespace std {
template<class Char,class Traits=char_traits<Char>> class basic_string_view;
template<> class basic_string_view<char,char_traits<char>> {
    const char* pointer_=nullptr;
    size_t count_=0;
    static constexpr size_t limit=static_cast<size_t>(__PTRDIFF_MAX__);
    constexpr const char* offset(size_t position) const noexcept {
        return position==0?pointer_:pointer_+position;
    }
    static constexpr bool valid(const char* p,size_t n) noexcept {
        return n<=limit && (n==0 || p!=nullptr);
    }
    static constexpr size_t terminated_count(const char* p) noexcept {
        if(!p)__builtin_trap();
        size_t n=0;
        while(n<limit && p[n]!='\0')++n;
        if(n==limit)__builtin_trap();
        return n;
    }
public:
    using traits_type=char_traits<char>;
    using value_type=char;
    using pointer=const char*;
    using const_pointer=const char*;
    using reference=const char&;
    using const_reference=const char&;
    using iterator=const char*;
    using const_iterator=const char*;
    using size_type=size_t;
    using difference_type=ptrdiff_t;
    static constexpr size_t npos=static_cast<size_t>(-1);
    constexpr basic_string_view() noexcept=default;
    constexpr basic_string_view(const char* p,size_t n) noexcept :pointer_(p),count_(n) {
        if(!valid(p,n))__builtin_trap();
    }
    constexpr basic_string_view(const char* p) noexcept :pointer_(p),count_(terminated_count(p)) {}
    basic_string_view(decltype(nullptr))=delete;
    constexpr const char* data() const noexcept {return pointer_;}
    constexpr size_t size() const noexcept {return count_;}
    constexpr size_t length() const noexcept {return count_;}
    constexpr size_t max_size() const noexcept {return limit;}
    constexpr bool empty() const noexcept {return count_==0;}
    constexpr const char* begin() const noexcept {return pointer_;}
    constexpr const char* end() const noexcept {return offset(count_);}
    constexpr const char& operator[](size_t index) const noexcept {
        if(index>=count_)__builtin_trap();
        return pointer_[index];
    }
    // Nonempty view precondition. Keep the existing Native checked
    // indexing fail-stop; back checks emptiness before subtraction.
    constexpr const_reference front() const noexcept {
        return (*this)[0];
    }
    constexpr const_reference back() const noexcept {
        if(empty())__builtin_trap();
        return (*this)[count_-1];
    }
    constexpr bool try_read(size_t index,char& output) const noexcept {
        if(index>=count_)return false;
        output=pointer_[index];
        return true;
    }
    static constexpr bool try_from(const char* p,size_t n,basic_string_view& output) noexcept {
        if(!valid(p,n))return false;
        output=basic_string_view(p,n);
        return true;
    }
    constexpr bool try_substr(size_t first,size_t count,basic_string_view& output) const noexcept {
        if(first>count_)return false;
        const size_t remaining=count_-first;
        output=basic_string_view(offset(first),count<remaining?count:remaining);
        return true;
    }
    constexpr bool try_remove_prefix(size_t count) noexcept {
        if(count>count_)return false;
        pointer_=offset(count);
        count_-=count;
        return true;
    }
    constexpr bool try_remove_suffix(size_t count) noexcept {
        if(count>count_)return false;
        count_-=count;
        return true;
    }
    constexpr void remove_prefix(size_t count) noexcept {
        if(!try_remove_prefix(count))__builtin_trap();
    }
    constexpr void remove_suffix(size_t count) noexcept {
        if(!try_remove_suffix(count))__builtin_trap();
    }
    constexpr int compare(basic_string_view other) const noexcept {
        const size_t common=count_<other.count_?count_:other.count_;
        for(size_t i=0;i<common;++i) {
            if(traits_type::lt(pointer_[i],other.pointer_[i]))return -1;
            if(traits_type::lt(other.pointer_[i],pointer_[i]))return 1;
        }
        return count_<other.count_?-1:count_>other.count_?1:0;
    }
    constexpr bool starts_with(basic_string_view prefix) const noexcept {
        if(prefix.count_>count_)return false;
        // Empty prefix succeeds without dereferencing either extent.
        for(size_t i=0;i<prefix.count_;++i)
            if(!traits_type::eq(pointer_[i],prefix.pointer_[i]))return false;
        return true;
    }
    constexpr bool starts_with(const char* prefix) const noexcept {
        // Reuse the actual checked NUL-terminated constructor.
        return starts_with(basic_string_view(prefix));
    }
    constexpr bool ends_with(basic_string_view suffix) const noexcept {
        if(suffix.count_>count_)return false;
        // The empty suffix succeeds even for the null/default view.
        // Never subtract before the bound check or form pointer+0 on
        // null. Nonempty suffix implies both readable extents are live.
        if(suffix.count_==0)return true;
        const size_t start=count_-suffix.count_;
        for(size_t i=0;i<suffix.count_;++i)
            if(!traits_type::eq(pointer_[start+i],suffix.pointer_[i]))return false;
        return true;
    }
    constexpr bool ends_with(const char* suffix) const noexcept {
        // Existing constructor enforces a valid NUL-terminated sequence
        // and rejects null with the same actual fail-closed guard.
        return ends_with(basic_string_view(suffix));
    }
    // Counted byte-set search. Reuse the actual character-traits find
    // kernel for membership; no owning copy or pointer arithmetic on
    // an empty view. Forward starts at pos, reverse clamps to size-1.
    constexpr size_type find_first_of(basic_string_view set,size_type pos=0) const noexcept {
        if(set.empty())return npos;
        for(size_type i=pos;i<count_;++i)
            if(traits_type::find(set.pointer_,set.count_,pointer_[i]))return i;
        return npos;
    }
    constexpr size_type find_last_of(basic_string_view set,size_type pos=npos) const noexcept {
        if(!count_||set.empty())return npos;
        size_type i=pos<count_?pos:count_-1;
        for(;;) {
            if(traits_type::find(set.pointer_,set.count_,pointer_[i]))return i;
            if(i==0)return npos;
            --i;
        }
    }
    constexpr size_type find_first_not_of(basic_string_view set,size_type pos=0) const noexcept {
        if(pos>=count_)return npos;
        if(set.empty())return pos;
        for(size_type i=pos;i<count_;++i)
            if(!traits_type::find(set.pointer_,set.count_,pointer_[i]))return i;
        return npos;
    }
    constexpr size_type find_first_of(char c,size_type pos=0) const noexcept {
        return find_first_of(basic_string_view(&c,1),pos);
    }
    // A single byte is exactly a one-member search set. Preserve the same
    // live counted range, position bounds and no-allocation behavior.
    constexpr size_type find(char c,size_type pos=0) const noexcept {
        return find_first_of(c,pos);
    }
    // Counted substring search: check the remaining extent before
    // subtraction and before accessing either pointer. No owning copy.
    constexpr size_type find(basic_string_view needle,size_type pos=0) const noexcept {
        if(pos>count_)return npos;
        if(needle.count_==0)return pos;
        if(needle.count_>count_-pos)return npos;
        if(needle.count_==1)return find(needle.pointer_[0],pos);
        const size_type last=count_-needle.count_;
        for(size_type i=pos;i<=last;++i) {
            size_type j=0;
            while(j<needle.count_&&traits_type::eq(pointer_[i+j],needle.pointer_[j]))++j;
            if(j==needle.count_)return i;
        }
        return npos;
    }
    constexpr size_type find(const char* needle,size_type pos=0) const noexcept {
        return find(basic_string_view(needle),pos);
    }
    constexpr size_type find_last_of(char c,size_type pos=npos) const noexcept {
        return find_last_of(basic_string_view(&c,1),pos);
    }
    // The reverse search for a single byte is the same one-member set.
    constexpr size_type rfind(char c,size_type pos=npos) const noexcept {
        return find_last_of(c,pos);
    }
    constexpr size_type find_first_not_of(char c,size_type pos=0) const noexcept {
        return find_first_not_of(basic_string_view(&c,1),pos);
    }
    constexpr size_type find_first_of(const char* text,size_type pos=0) const noexcept {
        return find_first_of(basic_string_view(text),pos);
    }
    constexpr size_type find_last_of(const char* text,size_type pos=npos) const noexcept {
        return find_last_of(basic_string_view(text),pos);
    }
    constexpr size_type find_first_not_of(const char* text,size_type pos=0) const noexcept {
        return find_first_not_of(basic_string_view(text),pos);
    }
    constexpr size_type find_first_of(const char* text,size_type pos,size_type n) const noexcept {
        return find_first_of(basic_string_view(text,n),pos);
    }
    constexpr size_type find_last_of(const char* text,size_type pos,size_type n) const noexcept {
        return find_last_of(basic_string_view(text,n),pos);
    }
    constexpr size_type find_first_not_of(const char* text,size_type pos,size_type n) const noexcept {
        return find_first_not_of(basic_string_view(text,n),pos);
    }
    // Reuse the checked same-owner slice. For a runtime call whose
    // failure branch remains, select the combined stdexcept runtime.
    constexpr basic_string_view substr(size_type pos=0,size_type count=npos) const {
        basic_string_view result;
        if(!try_substr(pos,count,result))
            cx::rt::native_exception_detail::throw_view_substr_out_of_range();
        return result;
    }
    // Throwing at() is not part of this selected dependency yet.
};
using string_view=basic_string_view<char,char_traits<char>>;
constexpr bool operator==(string_view lhs,string_view rhs) noexcept {return lhs.compare(rhs)==0;}
} // namespace std
