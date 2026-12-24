// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/span.hpp is the freestanding view; use <span> when hosted"
#endif
#ifndef _GLIBCXX_SPAN
#define _GLIBCXX_SPAN 1
#endif
#include <array>
#include <cstddef>
#include <concepts>
#include <iterator>
#include <type_traits>
#include <utility>
#include <bits/ptr_traits.h>
#include <bits/ranges_base.h>
#undef __cpp_lib_span
#define __cpp_lib_span 202002L
namespace std {
inline constexpr size_t dynamic_extent=size_t(-1);
template<class T,size_t Extent=dynamic_extent> class span;
}
namespace cx::detail::span {
template<std::size_t N> struct extent {
    constexpr explicit extent(std::size_t count) noexcept { if(count!=N) __builtin_trap(); }
    constexpr std::size_t size()const noexcept{return N;}
};
template<> struct extent<std::dynamic_extent> {
    std::size_t count;
    constexpr explicit extent(std::size_t n)noexcept:count(n){}
    constexpr std::size_t size()const noexcept{return count;}
};
template<class> inline constexpr bool is_span=false;
template<class T,std::size_t N> inline constexpr bool is_span<std::span<T,N>> = true;
template<class> inline constexpr bool is_array=false;
template<class T,std::size_t N> inline constexpr bool is_array<std::array<T,N>> = true;
template<class From,class To> concept compatible=std::is_convertible_v<From(*)[],To(*)[]>;
}
namespace std {
template<class T,size_t Extent> class span {
    static_assert(is_object_v<T>);
    static_assert(Extent==dynamic_extent || Extent<=__PTRDIFF_MAX__/sizeof(T));
    T* pointer_=nullptr;
    [[no_unique_address]] cx::detail::span::extent<Extent> extent_{Extent==dynamic_extent?0:Extent};
    constexpr void require_size(size_t n)const noexcept {
        if(n>__PTRDIFF_MAX__/sizeof(T) || (n && !pointer_)) __builtin_trap();
    }
    constexpr T* offset(size_t n)const noexcept{return n?pointer_+n:pointer_;}
public:
    using element_type=T;
    using value_type=remove_cv_t<T>;
    using size_type=size_t;
    using difference_type=ptrdiff_t;
    using pointer=T*;
    using const_pointer=const T*;
    using reference=T&;
    using const_reference=const T&;
    using iterator=T*;
    using reverse_iterator=std::reverse_iterator<iterator>;
    static constexpr size_t extent=Extent;
    constexpr span()noexcept requires(Extent==0 || Extent==dynamic_extent)=default;
    template<contiguous_iterator It>
        requires cx::detail::span::compatible<remove_reference_t<iter_reference_t<It>>,T>
    constexpr explicit(Extent!=dynamic_extent) span(It first,size_t count)noexcept
        :pointer_(std::to_address(first)),extent_(count){require_size(count);}
    template<contiguous_iterator It,sized_sentinel_for<It> End>
        requires(!is_convertible_v<End,size_t> &&
                 cx::detail::span::compatible<remove_reference_t<iter_reference_t<It>>,T>)
    constexpr explicit(Extent!=dynamic_extent) span(It first,End last)noexcept
        :span(first,first==last?size_t(0):static_cast<size_t>(last-first)){}
    template<class U,size_t N>
        requires((Extent==dynamic_extent || Extent==N) && cx::detail::span::compatible<U,T>)
    constexpr span(U(&source)[N])noexcept:pointer_(source),extent_(N){}
    template<class U,size_t N>
        requires((Extent==dynamic_extent || Extent==N) && cx::detail::span::compatible<U,T>)
    constexpr span(array<U,N>& source)noexcept:pointer_(source.data()),extent_(N){}
    template<class U,size_t N>
        requires((Extent==dynamic_extent || Extent==N) && cx::detail::span::compatible<const U,T>)
    constexpr span(const array<U,N>& source)noexcept:pointer_(source.data()),extent_(N){}
    template<class U,size_t N>
        requires((Extent==dynamic_extent || N==dynamic_extent || Extent==N) &&
                 cx::detail::span::compatible<U,T>)
    constexpr explicit(Extent!=dynamic_extent && N==dynamic_extent) span(const span<U,N>& source)noexcept
        :pointer_(source.data()),extent_(source.size()){require_size(source.size());}
    template<ranges::contiguous_range R>
        requires(ranges::sized_range<R> && (ranges::borrowed_range<R> || is_const_v<T>) &&
                 !cx::detail::span::is_span<remove_cvref_t<R>> &&
                 !cx::detail::span::is_array<remove_cvref_t<R>> &&
                 !is_array_v<remove_reference_t<R>> &&
                 cx::detail::span::compatible<remove_reference_t<ranges::range_reference_t<R>>,T>)
    constexpr explicit(Extent!=dynamic_extent) span(R&& source)
        :span(ranges::data(source),static_cast<size_t>(ranges::size(source))){}
    constexpr iterator begin()const noexcept{return pointer_;}
    constexpr iterator end()const noexcept{return offset(size());}
    constexpr reverse_iterator rbegin()const noexcept{return reverse_iterator(end());}
    constexpr reverse_iterator rend()const noexcept{return reverse_iterator(begin());}
    constexpr reference front()const noexcept{return (*this)[0];}
    constexpr reference back()const noexcept{return (*this)[size()?size()-1:0];}
    constexpr reference operator[](size_type index)const noexcept{
        if(index>=size())__builtin_trap();return pointer_[index];
    }
    constexpr reference at(size_type index)const{return (*this)[index];}
    constexpr pointer data()const noexcept{return pointer_;}
    constexpr size_type size()const noexcept{return extent_.size();}
    constexpr size_type size_bytes()const noexcept{return size()*sizeof(T);}
    [[nodiscard]]constexpr bool empty()const noexcept{return size()==0;}
    template<size_t Count> constexpr span<T,Count> first()const noexcept{
        static_assert(Extent==dynamic_extent || Count<=Extent);
        if(Count>size())__builtin_trap();return span<T,Count>(pointer_,Count);
    }
    constexpr span<T> first(size_t count)const noexcept{
        if(count>size())__builtin_trap();return span<T>(pointer_,count);
    }
    template<size_t Count> constexpr span<T,Count> last()const noexcept{
        static_assert(Extent==dynamic_extent || Count<=Extent);
        if(Count>size())__builtin_trap();return span<T,Count>(offset(size()-Count),Count);
    }
    constexpr span<T> last(size_t count)const noexcept{
        if(count>size())__builtin_trap();return span<T>(offset(size()-count),count);
    }
    template<size_t Offset,size_t Count=dynamic_extent>
    constexpr auto subspan()const noexcept{
        static_assert(Extent==dynamic_extent || Offset<=Extent);
        static_assert(Count==dynamic_extent || Extent==dynamic_extent || Count<=Extent-Offset);
        if(Offset>size() || (Count!=dynamic_extent && Count>size()-Offset))__builtin_trap();
        constexpr size_t N=Count!=dynamic_extent?Count:(Extent!=dynamic_extent?Extent-Offset:dynamic_extent);
        return span<T,N>(offset(Offset),Count==dynamic_extent?size()-Offset:Count);
    }
    constexpr span<T> subspan(size_t first,size_t count=dynamic_extent)const noexcept{
        if(first>size() || (count!=dynamic_extent && count>size()-first))__builtin_trap();
        return span<T>(offset(first),count==dynamic_extent?size()-first:count);
    }
};
template<class T,size_t N> span(T(&)[N])->span<T,N>;
template<class T,size_t N> span(array<T,N>&)->span<T,N>;
template<class T,size_t N> span(const array<T,N>&)->span<const T,N>;
template<contiguous_iterator It,class End> span(It,End)->span<remove_reference_t<iter_reference_t<It>>>;
template<ranges::contiguous_range R> span(R&&)->span<remove_reference_t<ranges::range_reference_t<R>>>;
template<class T,size_t N> requires(!is_volatile_v<T>)
constexpr auto as_bytes(span<T,N> view)noexcept{
    constexpr size_t Count=N==dynamic_extent?dynamic_extent:N*sizeof(T);
    return span<const byte,Count>(reinterpret_cast<const byte*>(view.data()),view.size_bytes());
}
template<class T,size_t N> requires(!is_const_v<T> && !is_volatile_v<T>)
constexpr auto as_writable_bytes(span<T,N> view)noexcept{
    constexpr size_t Count=N==dynamic_extent?dynamic_extent:N*sizeof(T);
    return span<byte,Count>(reinterpret_cast<byte*>(view.data()),view.size_bytes());
}
namespace ranges {
template<class T,size_t N> inline constexpr bool enable_borrowed_range<span<T,N>> = true;
template<class T,size_t N> inline constexpr bool enable_view<span<T,N>> = true;
}
}
