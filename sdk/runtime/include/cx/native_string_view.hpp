// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native string_view requires -ffreestanding"
#endif
#include <cstddef>
#include <cx/native_char_traits.hpp>
#if __cplusplus > 202002L
#define __cpp_lib_string_contains 202011L
#endif

// Selected non-owning views of char, wide and Unicode code units.
// Pointer construction requires a caller-owned live readable extent or
// a valid NUL-terminated character sequence. No owning range conversion,
// allocation, transcoding or custom Traits implementation.
// The combined Native runtime, not the header-only component, supplies
// the real typed exception provider for a non-constant substr failure.
namespace cx::rt::native_exception_detail {
[[noreturn]] void throw_view_substr_out_of_range();
}
namespace std {
template<class Char,class Traits=char_traits<Char>> class basic_string_view;
template<class Char> class basic_string_view<Char,char_traits<Char>> {
    const Char* pointer_=nullptr;
    size_t count_=0;
    enum : size_t { limit=static_cast<size_t>(__PTRDIFF_MAX__)/sizeof(Char), no_match=static_cast<size_t>(-1) };
    constexpr const Char* offset(size_t position) const noexcept {
        return position==0?pointer_:pointer_+position;
    }
    static constexpr bool valid(const Char* p,size_t n) noexcept {
        return n<=limit && (n==0 || p!=nullptr);
    }
    static constexpr size_t terminated_count(const Char* p) noexcept {
        if(!p)__builtin_trap();
        size_t n=0;
        while(n<limit && p[n]!=Char{})++n;
        if(n==limit)__builtin_trap();
        return n;
    }
public:
    using traits_type=char_traits<Char>;
    using value_type=typename traits_type::char_type;
    using pointer=const Char*;
    using const_pointer=const Char*;
    using reference=const Char&;
    using const_reference=const Char&;
    using iterator=const Char*;
    using const_iterator=const Char*;
    using size_type=size_t;
    using difference_type=ptrdiff_t;
    static constexpr size_t npos=no_match;
    constexpr basic_string_view() noexcept=default;
    constexpr basic_string_view(const Char* p,size_t n) noexcept :pointer_(p),count_(n) {
        if(!valid(p,n))__builtin_trap();
    }
    constexpr basic_string_view(const Char* p) noexcept :pointer_(p),count_(terminated_count(p)) {}
    basic_string_view(decltype(nullptr))=delete;
    constexpr const Char* data() const noexcept {return pointer_;}
    constexpr size_t size() const noexcept {return count_;}
    constexpr size_t length() const noexcept {return count_;}
    constexpr size_t max_size() const noexcept {return limit;}
    constexpr bool empty() const noexcept {return count_==0;}
    constexpr const Char* begin() const noexcept {return pointer_;}
    constexpr const Char* end() const noexcept {return offset(count_);}
    constexpr const Char& operator[](size_t index) const noexcept {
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
    constexpr bool try_read(size_t index,Char& output) const noexcept {
        if(index>=count_)return false;
        output=pointer_[index];
        return true;
    }
    static constexpr bool try_from(const Char* p,size_t n,basic_string_view& output) noexcept {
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
    constexpr int compare(size_type pos,size_type count,basic_string_view other) const {
        return substr(pos,count).compare(other);
    }
    constexpr int compare(size_type pos,size_type count,basic_string_view other,
                          size_type other_pos,size_type other_count=npos) const {
        return substr(pos,count).compare(other.substr(other_pos,other_count));
    }
    constexpr int compare(size_type pos,size_type count,const Char* text,size_type length) const {
        return substr(pos,count).compare(basic_string_view(text,length));
    }
    constexpr bool starts_with(Char prefix) const noexcept {
        return count_!=0 && traits_type::eq(pointer_[0],prefix);
    }
    constexpr bool starts_with(basic_string_view prefix) const noexcept {
        if(prefix.count_>count_)return false;
        // Empty prefix succeeds without dereferencing either extent.
        for(size_t i=0;i<prefix.count_;++i)
            if(!traits_type::eq(pointer_[i],prefix.pointer_[i]))return false;
        return true;
    }
    constexpr bool starts_with(const Char* prefix) const noexcept {
        // Reuse the actual checked NUL-terminated constructor.
        return starts_with(basic_string_view(prefix));
    }
    constexpr bool ends_with(Char suffix) const noexcept {
        return count_!=0 && traits_type::eq(pointer_[count_-1],suffix);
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
    constexpr bool ends_with(const Char* suffix) const noexcept {
        // Existing constructor enforces a valid NUL-terminated sequence
        // and rejects null with the same actual fail-closed guard.
        return ends_with(basic_string_view(suffix));
    }
#if __cplusplus > 202002L
    constexpr bool contains(Char c) const noexcept { return find(c)!=no_match; }
    constexpr bool contains(basic_string_view needle) const noexcept { return find(needle)!=no_match; }
    constexpr bool contains(const Char* needle) const { return find(needle)!=no_match; }
#endif
    // Counted code-unit set search. Reuse the actual character-traits find
    // kernel for membership; no owning copy or pointer arithmetic on
    // an empty view. Forward starts at pos, reverse clamps to size-1.
    constexpr size_type find_first_of(basic_string_view set,size_type pos=0) const noexcept {
        if(set.empty())return no_match;
        for(size_type i=pos;i<count_;++i)
            if(traits_type::find(set.pointer_,set.count_,pointer_[i]))return i;
        return no_match;
    }
    constexpr size_type find_last_of(basic_string_view set,size_type pos=npos) const noexcept {
        if(!count_||set.empty())return no_match;
        size_type i=pos<count_?pos:count_-1;
        for(;;) {
            if(traits_type::find(set.pointer_,set.count_,pointer_[i]))return i;
            if(i==0)return no_match;
            --i;
        }
    }
    constexpr size_type find_last_not_of(basic_string_view set,size_type pos=npos) const noexcept {
        if(!count_)return no_match;
        size_type i=pos<count_?pos:count_-1;
        if(set.empty())return i;
        for(;;) {
            if(!traits_type::find(set.pointer_,set.count_,pointer_[i]))return i;
            if(i==0)return no_match;
            --i;
        }
    }
    constexpr size_type find_first_not_of(basic_string_view set,size_type pos=0) const noexcept {
        if(pos>=count_)return no_match;
        if(set.empty())return pos;
        for(size_type i=pos;i<count_;++i)
            if(!traits_type::find(set.pointer_,set.count_,pointer_[i]))return i;
        return no_match;
    }
    constexpr size_type find_first_of(Char c,size_type pos=0) const noexcept {
        return find_first_of(basic_string_view(&c,1),pos);
    }
    // A single code unit is exactly a one-member search set. Preserve the same
    // live counted range, position bounds and no-allocation behavior.
    constexpr size_type find(Char c,size_type pos=0) const noexcept {
        return find_first_of(c,pos);
    }
    // Counted substring search: check the remaining extent before
    // subtraction and before accessing either pointer. No owning copy.
    constexpr size_type find(basic_string_view needle,size_type pos=0) const noexcept {
        if(pos>count_)return no_match;
        if(needle.count_==0)return pos;
        if(needle.count_>count_-pos)return no_match;
        if(needle.count_==1)return find(needle.pointer_[0],pos);
        const size_type last=count_-needle.count_;
        for(size_type i=pos;i<=last;++i) {
            size_type j=0;
            while(j<needle.count_&&traits_type::eq(pointer_[i+j],needle.pointer_[j]))++j;
            if(j==needle.count_)return i;
        }
        return no_match;
    }
    constexpr size_type find(const Char* needle,size_type pos=0) const noexcept {
        return find(basic_string_view(needle),pos);
    }
    constexpr size_type find(const Char* needle,size_type pos,size_type count) const noexcept {
        return find(basic_string_view(needle,count),pos);
    }
    constexpr size_type find_last_of(Char c,size_type pos=npos) const noexcept {
        return find_last_of(basic_string_view(&c,1),pos);
    }
    // The reverse search for a single byte is the same one-member set.
    constexpr size_type rfind(Char c,size_type pos=npos) const noexcept {
        return find_last_of(c,pos);
    }
    constexpr size_type rfind(basic_string_view needle,size_type pos=npos) const noexcept {
        if(needle.count_>count_)return no_match;
        const size_type last=count_-needle.count_;
        size_type i=pos<last?pos:last;
        if(!needle.count_)return i;
        for(;;) {
            size_type j=0;
            while(j<needle.count_&&traits_type::eq(pointer_[i+j],needle.pointer_[j]))++j;
            if(j==needle.count_)return i;
            if(!i)return no_match;
            --i;
        }
    }
    constexpr size_type rfind(const Char* needle,size_type pos=npos) const noexcept {
        return rfind(basic_string_view(needle),pos);
    }
    constexpr size_type rfind(const Char* needle,size_type pos,size_type count) const noexcept {
        return rfind(basic_string_view(needle,count),pos);
    }
    constexpr size_type find_first_not_of(Char c,size_type pos=0) const noexcept {
        return find_first_not_of(basic_string_view(&c,1),pos);
    }
    constexpr size_type find_last_not_of(Char c,size_type pos=npos) const noexcept {
        return find_last_not_of(basic_string_view(&c,1),pos);
    }
    constexpr size_type find_first_of(const Char* text,size_type pos=0) const noexcept {
        return find_first_of(basic_string_view(text),pos);
    }
    constexpr size_type find_last_of(const Char* text,size_type pos=npos) const noexcept {
        return find_last_of(basic_string_view(text),pos);
    }
    constexpr size_type find_first_not_of(const Char* text,size_type pos=0) const noexcept {
        return find_first_not_of(basic_string_view(text),pos);
    }
    constexpr size_type find_last_not_of(const Char* text,size_type pos=npos) const noexcept {
        return find_last_not_of(basic_string_view(text),pos);
    }
    constexpr size_type find_first_of(const Char* text,size_type pos,size_type n) const noexcept {
        return find_first_of(basic_string_view(text,n),pos);
    }
    constexpr size_type find_last_of(const Char* text,size_type pos,size_type n) const noexcept {
        return find_last_of(basic_string_view(text,n),pos);
    }
    constexpr size_type find_first_not_of(const Char* text,size_type pos,size_type n) const noexcept {
        return find_first_not_of(basic_string_view(text,n),pos);
    }
    constexpr size_type find_last_not_of(const Char* text,size_type pos,size_type n) const noexcept {
        return find_last_not_of(basic_string_view(text,n),pos);
    }
    // Reuse the checked same-owner slice. For a runtime call whose
    // failure branch remains, select the combined stdexcept runtime.
    constexpr basic_string_view substr(size_type pos=0,size_type count=npos) const {
        basic_string_view result;
        if(!try_substr(pos,count,result))
            cx::rt::native_exception_detail::throw_view_substr_out_of_range();
        return result;
    }
    constexpr const_reference at(size_type index) const {
        // Share the existing out_of_range provider. A folded successful
        // access remains usable with only the header component.
        if(index>=count_)cx::rt::native_exception_detail::throw_view_substr_out_of_range();
        return pointer_[index];
    }
    friend constexpr bool operator==(basic_string_view lhs,basic_string_view rhs) noexcept {return lhs.compare(rhs)==0;}
    friend constexpr bool operator<(basic_string_view lhs,basic_string_view rhs) noexcept {return lhs.compare(rhs)<0;}
    friend constexpr bool operator>(basic_string_view lhs,basic_string_view rhs) noexcept {return lhs.compare(rhs)>0;}
    friend constexpr bool operator<=(basic_string_view lhs,basic_string_view rhs) noexcept {return lhs.compare(rhs)<=0;}
    friend constexpr bool operator>=(basic_string_view lhs,basic_string_view rhs) noexcept {return lhs.compare(rhs)>=0;}
};
using string_view=basic_string_view<char>;
using wstring_view=basic_string_view<wchar_t>;
using u16string_view=basic_string_view<char16_t>;
using u32string_view=basic_string_view<char32_t>;
#if __cplusplus >= 202002L
using u8string_view=basic_string_view<char8_t>;
#endif
} // namespace std
