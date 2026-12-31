// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native span requires -ffreestanding"
#endif
#include <array>
#include <cstddef>
#include <cx/type_traits_core.hpp>

// A finite Native non-owning view. The pointer+count constructor requires
// a caller-owned, live contiguous sequence. Null/count/size arithmetic
// checks cannot prove arbitrary raw pointer provenance or lifetime.
namespace cx::rt::native_span_detail {
template<class U,class T> inline constexpr bool compatible =
    is_same<remove_cv_t<U>,remove_cv_t<T>>::value &&
    (!is_const<U>::value || is_const<T>::value) &&
    is_same<U,typename remove_volatile<U>::type>::value;
}

namespace std {
template<class T,class Alloc> class vector;
template<class Char,class Traits> class basic_string_view;
inline constexpr size_t dynamic_extent=static_cast<size_t>(-1);

template<class T,size_t Extent=dynamic_extent> class span {
    static_assert(!cx::rt::is_reference<T>::value);
    static_assert(cx::rt::is_same<T,typename cx::rt::remove_volatile<T>::type>::value);
    // A span borrows live objects without copying or destroying them.
    // A mutable borrow also permits moving a request's owning payload out.
    static_assert(__is_object(T) && __is_nothrow_destructible(cx::rt::remove_cv_t<T>),
                  "selected span requires a nonthrowing object element");
    static_assert(alignof(T)<=16,
                  "selected span element exceeds supported extent");
    static constexpr size_t max_count=static_cast<size_t>(__PTRDIFF_MAX__)/sizeof(T);
    static_assert(Extent==dynamic_extent || Extent<=max_count);
    T* pointer_=nullptr;
    size_t count_=0;
    static constexpr bool valid(T* pointer,size_t count) noexcept {
        return count<=max_count && (count==0 || pointer!=nullptr) &&
               (Extent==dynamic_extent || count==Extent);
    }
    constexpr T* offset(size_t n) const noexcept {
        return n==0 ? pointer_ : pointer_+n;
    }
public:
    using element_type=T;
    using value_type=cx::rt::remove_cv_t<T>;
    using size_type=size_t;
    using difference_type=ptrdiff_t;
    using pointer=T*;
    using reference=T&;
    using iterator=T*;
    static constexpr size_t extent=Extent;
    constexpr span() noexcept requires (Extent==dynamic_extent || Extent==0) = default;
    constexpr explicit(Extent!=dynamic_extent) span(T* data,size_t count) noexcept
        :pointer_(data),count_(count) {
        if(!valid(data,count))__builtin_trap();
    }
    template<class U,size_t N>
        requires ((Extent==dynamic_extent || Extent==N) &&
                  cx::rt::native_span_detail::compatible<U,T>)
    constexpr span(U (&source)[N]) noexcept :span(source,N) {}
    template<class U,size_t N>
        requires ((Extent==dynamic_extent || Extent==N) &&
                  cx::rt::native_span_detail::compatible<U,T>)
    constexpr span(array<U,N>& source) noexcept :span(source.data(),N) {}
    template<class U,size_t N>
        requires ((Extent==dynamic_extent || Extent==N) &&
                  cx::rt::native_span_detail::compatible<const U,T>)
    constexpr span(const array<U,N>& source) noexcept :span(source.data(),N) {}
    // Const elements can be borrowed via const array& until the end of
    // the full expression. A mutable span needs an lvalue owner.
    template<class U,size_t N> requires (!cx::rt::is_const<T>::value)
    span(array<U,N>&&) = delete;
    template<class U,size_t N> requires (!cx::rt::is_const<T>::value)
    span(const array<U,N>&&) = delete;
    template<class U,class A>
        requires (cx::rt::native_span_detail::compatible<U,T> && !cx::rt::is_same<U,bool>::value)
    explicit(Extent!=dynamic_extent) span(vector<U,A>& source) noexcept :span(source.data(),source.size()) {}
    template<class U,class A>
        requires (cx::rt::native_span_detail::compatible<const U,T> && !cx::rt::is_same<U,bool>::value)
    explicit(Extent!=dynamic_extent) span(const vector<U,A>& source) noexcept :span(source.data(),source.size()) {}
    template<class Traits> requires (cx::rt::is_same<T,const char>::value)
    constexpr explicit(Extent!=dynamic_extent) span(basic_string_view<char,Traits> source) noexcept
        :span(source.data(),source.size()) {}
    // As for a contiguous range, a temporary owner can supply const
    // elements for one full expression. The view does not extend its life.
    template<class U,class A> requires (!cx::rt::is_const<T>::value)
    span(vector<U,A>&&) = delete;
    template<class U,class A> requires (!cx::rt::is_const<T>::value)
    span(const vector<U,A>&&) = delete;
    template<class U,size_t N>
        requires ((Extent==dynamic_extent || Extent==N || N==dynamic_extent) &&
                  cx::rt::native_span_detail::compatible<U,T>)
    constexpr explicit(Extent!=dynamic_extent && N==dynamic_extent)
    span(const span<U,N>& source) noexcept :span(source.data(),source.size()) {}
    constexpr T* data() const noexcept { return pointer_; }
    constexpr size_t size() const noexcept { return count_; }
    constexpr size_t size_bytes() const noexcept { return count_*sizeof(T); }
    constexpr bool empty() const noexcept { return count_==0; }
    constexpr T* begin() const noexcept { return pointer_; }
    constexpr T* end() const noexcept { return offset(count_); }
    constexpr T& operator[](size_t index) const noexcept {
        if(index>=count_)__builtin_trap();
        return pointer_[index];
    }
    constexpr reference front() const noexcept { return (*this)[0]; }
    constexpr reference back() const noexcept { return (*this)[count_-1]; }
    // Explicit checked forms; rejected inputs leave the output untouched.
    // A non-null raw pointer still requires the caller's live extent.
    static constexpr bool try_from(T* data,size_t count,span& output) noexcept {
        if(!valid(data,count))return false;
        output=span(data,count);
        return true;
    }
    constexpr bool try_at(size_t index,T*& output) const noexcept {
        if(index>=count_)return false;
        output=offset(index);
        return true;
    }
    constexpr bool try_subspan(size_t first,size_t count,span<T>& output) const noexcept {
        if(first>count_)return false;
        const size_t remaining=count_-first;
        if(count!=dynamic_extent && count>remaining)return false;
        output=span<T>(offset(first),count==dynamic_extent?remaining:count);
        return true;
    }
    constexpr span<T> subspan(size_t first,size_t count=dynamic_extent) const noexcept {
        span<T> result;
        if(!try_subspan(first,count,result))__builtin_trap();
        return result;
    }
    constexpr span<T> first(size_t count) const noexcept {
        if(count>count_)__builtin_trap();
        return span<T>(pointer_,count);
    }
    constexpr span<T> last(size_t count) const noexcept {
        if(count>count_)__builtin_trap();
        return span<T>(offset(count_-count),count);
    }
};
template<class T,size_t N> span(T (&)[N])->span<T,N>;
template<class T,size_t N> span(array<T,N>&)->span<T,N>;
template<class T,size_t N> span(const array<T,N>&)->span<const T,N>;
template<class T,class A> span(vector<T,A>&)->span<T>;
template<class T,class A> span(const vector<T,A>&)->span<const T>;
template<class Traits> span(basic_string_view<char,Traits>)->span<const char>;
// Byte views borrow the same object representation. The checked element
// extent above bounds the product, including fixed spans. The const path
// never exposes writable access.
template<class T,size_t N>
span<const byte,N==dynamic_extent ? dynamic_extent : N*sizeof(T)>
as_bytes(span<T,N> source) noexcept {
    using result = span<const byte,N==dynamic_extent ? dynamic_extent : N*sizeof(T)>;
    return result(reinterpret_cast<const byte*>(source.data()),source.size_bytes());
}
template<class T,size_t N> requires (!cx::rt::is_const<T>::value)
span<byte,N==dynamic_extent ? dynamic_extent : N*sizeof(T)>
as_writable_bytes(span<T,N> source) noexcept {
    using result = span<byte,N==dynamic_extent ? dynamic_extent : N*sizeof(T)>;
    return result(reinterpret_cast<byte*>(source.data()),source.size_bytes());
}
} // namespace std
