// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/string_view.hpp is the freestanding view; use <string_view> when hosted"
#endif
#ifndef _GLIBCXX_STRING_VIEW
#define _GLIBCXX_STRING_VIEW 1
#endif
#include <bits/char_traits.h>
#include <bits/ranges_base.h>
#include <bits/ptr_traits.h>
#include "iosfwd.hpp"
#include <compare>
#include <concepts>
#include <cstddef>
#include <bits/stl_iterator.h>
#include <bits/iterator_concepts.h>
#include <iosfwd>
#include <limits>
#include <type_traits>
#include <utility>
namespace cx::detail::text_view {
template<class Traits,class=void>struct category{using type=std::weak_ordering;};
template<class Traits>struct category<Traits,std::void_t<typename Traits::comparison_category>>{
    using type=typename Traits::comparison_category;
};
}
namespace std {
constexpr size_t __sv_check(size_t size,size_t position,const char*) {
    if(position>size)__builtin_trap();return position;
}
constexpr size_t __sv_limit(size_t size,size_t position,size_t count)noexcept{
    return count<size-position?count:size-position;
}
namespace __detail{
template<class Traits>constexpr auto __string_view_cmp_cat(int result)noexcept{
    using R=typename cx::detail::text_view::category<Traits>::type;
    return static_cast<R>(result<=>0);
}
}
template<class Char,class Traits=char_traits<Char>>class basic_string_view{
    static_assert(is_same_v<typename Traits::char_type,Char>);
    static_assert(is_trivial_v<Char> && is_standard_layout_v<Char>);
    const Char* pointer_=nullptr;
    size_t count_=0;
    constexpr const Char* offset(size_t n)const noexcept{return n?pointer_+n:pointer_;}
    static constexpr size_t minimum(size_t a,size_t b)noexcept{return a<b?a:b;}
public:
    using traits_type=Traits;
    using value_type=Char;
    using pointer=Char*;
    using const_pointer=const Char*;
    using reference=Char&;
    using const_reference=const Char&;
    using const_iterator=const Char*;
    using iterator=const_iterator;
    using const_reverse_iterator=std::reverse_iterator<const_iterator>;
    using reverse_iterator=const_reverse_iterator;
    using size_type=size_t;
    using difference_type=ptrdiff_t;
    static constexpr size_type npos=size_type(-1);
    constexpr basic_string_view()noexcept=default;
    constexpr basic_string_view(const Char* text,size_type count)noexcept:pointer_(text),count_(count){
        if((count && !text) || count>max_size())__builtin_trap();
    }
    constexpr basic_string_view(const Char* text):pointer_(text){
        if(!text)__builtin_trap();count_=Traits::length(text);
    }
    basic_string_view(nullptr_t)=delete;
    template<contiguous_iterator It,sized_sentinel_for<It> End>
        requires(is_same_v<iter_value_t<It>,Char> && !is_convertible_v<End,size_type> &&
                 is_convertible_v<decltype(std::to_address(declval<It>())),const Char*>)
    constexpr basic_string_view(It first,End last)
        :basic_string_view(std::to_address(first),first==last?size_type(0):size_type(last-first)){}
    template<ranges::contiguous_range R>
        requires(ranges::sized_range<R> && is_same_v<ranges::range_value_t<R>,Char> &&
                 !is_same_v<remove_cvref_t<R>,basic_string_view> &&
                 !is_convertible_v<R,const Char*> &&
                 !requires(remove_cvref_t<R>& value){value.operator basic_string_view();})
    constexpr explicit basic_string_view(R&& source)
        :basic_string_view(ranges::data(source),ranges::size(source)){}
    constexpr const_iterator begin()const noexcept{return pointer_;}
    constexpr const_iterator cbegin()const noexcept{return pointer_;}
    constexpr const_iterator end()const noexcept{return offset(count_);}
    constexpr const_iterator cend()const noexcept{return end();}
    constexpr const_reverse_iterator rbegin()const noexcept{return const_reverse_iterator(end());}
    constexpr const_reverse_iterator crbegin()const noexcept{return rbegin();}
    constexpr const_reverse_iterator rend()const noexcept{return const_reverse_iterator(begin());}
    constexpr const_reverse_iterator crend()const noexcept{return rend();}
    constexpr const_pointer data()const noexcept{return pointer_;}
    constexpr size_type size()const noexcept{return count_;}
    constexpr size_type length()const noexcept{return count_;}
    constexpr size_type max_size()const noexcept{return __PTRDIFF_MAX__/sizeof(Char);}
    [[nodiscard]]constexpr bool empty()const noexcept{return !count_;}
    constexpr const_reference operator[](size_type position)const noexcept{
        if(position>=count_)__builtin_trap();return pointer_[position];
    }
    constexpr const_reference at(size_type position)const{return (*this)[position];}
    constexpr const_reference front()const noexcept{return (*this)[0];}
    constexpr const_reference back()const noexcept{return (*this)[count_?count_-1:0];}
    constexpr void remove_prefix(size_type count)noexcept{
        if(count>count_)__builtin_trap();pointer_=offset(count);count_-=count;
    }
    constexpr void remove_suffix(size_type count)noexcept{
        if(count>count_)__builtin_trap();count_-=count;
    }
    constexpr void swap(basic_string_view& other)noexcept{
        const auto p=pointer_;pointer_=other.pointer_;other.pointer_=p;
        const auto n=count_;count_=other.count_;other.count_=n;
    }
    constexpr size_type copy(Char* output,size_type count,size_type position=0)const{
        if(position>count_)__builtin_trap();
        const auto copied=minimum(count,count_-position);
        if(copied){if(!output)__builtin_trap();Traits::copy(output,offset(position),copied);}
        return copied;
    }
    constexpr basic_string_view substr(size_type position=0,size_type count=npos)const{
        if(position>count_)__builtin_trap();return {offset(position),minimum(count,count_-position)};
    }
    constexpr int compare(basic_string_view other)const noexcept{
        const auto length=minimum(count_,other.count_);
        if(length){const int result=Traits::compare(pointer_,other.pointer_,length);if(result)return result;}
        return count_<other.count_?-1:count_>other.count_?1:0;
    }
    constexpr int compare(size_type position,size_type count,basic_string_view other)const{
        return substr(position,count).compare(other);
    }
    constexpr int compare(size_type position,size_type count,basic_string_view other,
                          size_type other_position,size_type other_count=npos)const{
        return substr(position,count).compare(other.substr(other_position,other_count));
    }
    constexpr int compare(const Char* other)const{return compare(basic_string_view(other));}
    constexpr int compare(size_type position,size_type count,const Char* other)const{
        return substr(position,count).compare(basic_string_view(other));
    }
    constexpr int compare(size_type position,size_type count,const Char* other,size_type length)const{
        return substr(position,count).compare(basic_string_view(other,length));
    }
    constexpr bool starts_with(basic_string_view other)const noexcept{
        return other.size()<=count_ && substr(0,other.size()).compare(other)==0;
    }
    constexpr bool starts_with(Char c)const noexcept{return count_ && Traits::eq(pointer_[0],c);}
    constexpr bool starts_with(const Char* text)const{return starts_with(basic_string_view(text));}
    constexpr bool ends_with(basic_string_view other)const noexcept{
        return other.size()<=count_ && substr(count_-other.size()).compare(other)==0;
    }
    constexpr bool ends_with(Char c)const noexcept{return count_ && Traits::eq(pointer_[count_-1],c);}
    constexpr bool ends_with(const Char* text)const{return ends_with(basic_string_view(text));}
    constexpr bool contains(basic_string_view other)const noexcept{return find(other)!=npos;}
    constexpr bool contains(Char c)const noexcept{return find(c)!=npos;}
    constexpr bool contains(const Char* text)const{return find(text)!=npos;}
    constexpr size_type find(basic_string_view needle,size_type position=0)const noexcept{
        if(position>count_ || needle.size()>count_-position)return npos;
        if(needle.empty())return position;
        const auto final=count_-needle.size();
        for(auto i=position;i<=final;++i)
            if(Traits::eq(pointer_[i],needle.pointer_[0]) && Traits::compare(offset(i),needle.pointer_,needle.size())==0)return i;
        return npos;
    }
    constexpr size_type find(Char c,size_type position=0)const noexcept{
        for(auto i=position;i<count_;++i)if(Traits::eq(pointer_[i],c))return i;return npos;
    }
    constexpr size_type find(const Char* text,size_type position,size_type length)const{return find({text,length},position);}
    constexpr size_type find(const Char* text,size_type position=0)const{return find(basic_string_view(text),position);}
    constexpr size_type rfind(basic_string_view needle,size_type position=npos)const noexcept{
        if(needle.size()>count_)return npos;
        auto i=minimum(position,count_-needle.size());
        if(needle.empty())return i;
        for(;;){if(Traits::compare(offset(i),needle.pointer_,needle.size())==0)return i;if(!i)break;--i;}
        return npos;
    }
    constexpr size_type rfind(Char c,size_type position=npos)const noexcept{
        if(!count_)return npos;auto i=minimum(position,count_-1);
        for(;;){if(Traits::eq(pointer_[i],c))return i;if(!i)break;--i;}return npos;
    }
    constexpr size_type rfind(const Char* text,size_type position,size_type length)const{return rfind({text,length},position);}
    constexpr size_type rfind(const Char* text,size_type position=npos)const{return rfind(basic_string_view(text),position);}
    constexpr size_type find_first_of(basic_string_view set,size_type position=0)const noexcept{
        for(auto i=position;i<count_;++i)if(set.find(pointer_[i])!=npos)return i;return npos;
    }
    constexpr size_type find_first_of(Char c,size_type position=0)const noexcept{return find(c,position);}
    constexpr size_type find_first_of(const Char* text,size_type position,size_type length)const{return find_first_of({text,length},position);}
    constexpr size_type find_first_of(const Char* text,size_type position=0)const{return find_first_of(basic_string_view(text),position);}
    constexpr size_type find_last_of(basic_string_view set,size_type position=npos)const noexcept{
        if(!count_)return npos;auto i=minimum(position,count_-1);
        for(;;){if(set.find(pointer_[i])!=npos)return i;if(!i)break;--i;}return npos;
    }
    constexpr size_type find_last_of(Char c,size_type position=npos)const noexcept{return rfind(c,position);}
    constexpr size_type find_last_of(const Char* text,size_type position,size_type length)const{return find_last_of({text,length},position);}
    constexpr size_type find_last_of(const Char* text,size_type position=npos)const{return find_last_of(basic_string_view(text),position);}
    constexpr size_type find_first_not_of(basic_string_view set,size_type position=0)const noexcept{
        for(auto i=position;i<count_;++i)if(set.find(pointer_[i])==npos)return i;return npos;
    }
    constexpr size_type find_first_not_of(Char c,size_type position=0)const noexcept{
        for(auto i=position;i<count_;++i)if(!Traits::eq(pointer_[i],c))return i;return npos;
    }
    constexpr size_type find_first_not_of(const Char* text,size_type position,size_type length)const{return find_first_not_of({text,length},position);}
    constexpr size_type find_first_not_of(const Char* text,size_type position=0)const{return find_first_not_of(basic_string_view(text),position);}
    constexpr size_type find_last_not_of(basic_string_view set,size_type position=npos)const noexcept{
        if(!count_)return npos;auto i=minimum(position,count_-1);
        for(;;){if(set.find(pointer_[i])==npos)return i;if(!i)break;--i;}return npos;
    }
    constexpr size_type find_last_not_of(Char c,size_type position=npos)const noexcept{
        if(!count_)return npos;auto i=minimum(position,count_-1);
        for(;;){if(!Traits::eq(pointer_[i],c))return i;if(!i)break;--i;}return npos;
    }
    constexpr size_type find_last_not_of(const Char* text,size_type position,size_type length)const{return find_last_not_of({text,length},position);}
    constexpr size_type find_last_not_of(const Char* text,size_type position=npos)const{return find_last_not_of(basic_string_view(text),position);}
};
template<contiguous_iterator It,sized_sentinel_for<It> End>
basic_string_view(It,End)->basic_string_view<iter_value_t<It>>;
template<ranges::contiguous_range R>basic_string_view(R&&)->basic_string_view<ranges::range_value_t<R>>;
template<class C,class T>constexpr bool operator==(basic_string_view<C,T> a,type_identity_t<basic_string_view<C,T>> b)noexcept{
    return a.compare(b)==0;
}
template<class C,class T>constexpr auto operator<=>(basic_string_view<C,T> a,type_identity_t<basic_string_view<C,T>> b)noexcept{
    return __detail::__string_view_cmp_cat<T>(a.compare(b));
}
template<class C,class T>basic_ostream<C,T>& operator<<(basic_ostream<C,T>& output,basic_string_view<C,T> view){
    return __ostream_insert(output,view.data(),static_cast<streamsize>(view.size()));
}
using string_view=basic_string_view<char>;
using wstring_view=basic_string_view<wchar_t>;
using u8string_view=basic_string_view<char8_t>;
using u16string_view=basic_string_view<char16_t>;
using u32string_view=basic_string_view<char32_t>;
inline namespace literals{inline namespace string_view_literals{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wliteral-suffix"
constexpr string_view operator""sv(const char* p,size_t n)noexcept{return {p,n};}
constexpr wstring_view operator""sv(const wchar_t* p,size_t n)noexcept{return {p,n};}
constexpr u8string_view operator""sv(const char8_t* p,size_t n)noexcept{return {p,n};}
constexpr u16string_view operator""sv(const char16_t* p,size_t n)noexcept{return {p,n};}
constexpr u32string_view operator""sv(const char32_t* p,size_t n)noexcept{return {p,n};}
#pragma GCC diagnostic pop
}}
namespace ranges{
template<class C,class T>inline constexpr bool enable_view<basic_string_view<C,T>> = true;
template<class C,class T>inline constexpr bool enable_borrowed_range<basic_string_view<C,T>> = true;
}
}
#undef __cpp_lib_string_view
#define __cpp_lib_string_view 201803L
#undef __cpp_lib_string_contains
#define __cpp_lib_string_contains 202011L

#include "text_hash.hpp"
