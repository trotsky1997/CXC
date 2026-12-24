// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/mdspan_extents.hpp requires the freestanding SDK; use <mdspan> when hosted"
#endif
#include <array>
#include <span>
#include <cstddef>
#include <exception>
#include <limits>
#include <type_traits>
#include <utility>
namespace std{template<class IndexType,size_t... Extents>class extents;}
namespace cx::detail::md{
[[noreturn]] inline void failure()noexcept{std::terminate();}
template<class T>inline constexpr bool index_argument=
    std::is_integral_v<std::remove_cvref_t<T>> && !std::is_same_v<std::remove_cvref_t<T>,bool>;
template<class I,class V>requires index_argument<V>
constexpr I cast(V value)noexcept{
    using Source=std::remove_cvref_t<V>;
    if constexpr(std::is_signed_v<Source>)if(value<0)failure();
    using Unsigned=std::make_unsigned_t<Source>;
    if constexpr(std::numeric_limits<Unsigned>::digits>std::numeric_limits<I>::digits)
        if(static_cast<Unsigned>(value)>static_cast<Unsigned>(std::numeric_limits<I>::max()))failure();
    return static_cast<I>(value);
}
template<class I>constexpr I limit()noexcept{
    if constexpr(std::numeric_limits<I>::digits>std::numeric_limits<std::size_t>::digits)
        return static_cast<I>(std::numeric_limits<std::size_t>::max());
    else return std::numeric_limits<I>::max();
}
template<class I>constexpr I multiply(I left,I right)noexcept{
    if(left && right>limit<I>()/left)failure();return left*right;
}
template<class I>constexpr I add(I left,I right)noexcept{
    if(right>limit<I>()-left)failure();return left+right;
}
template<class I>constexpr bool static_fits(std::size_t value)noexcept{
    if constexpr(std::numeric_limits<I>::digits>=std::numeric_limits<std::size_t>::digits)return true;
    else return value<=static_cast<std::size_t>(std::numeric_limits<I>::max());
}
template<class I,class Sequence>struct dynamic_extents;
template<class I,std::size_t... N>struct dynamic_extents<I,std::index_sequence<N...>>{
    using type=std::extents<I,((void)N,std::dynamic_extent)...>;
};
}
namespace std{
template<class IndexType,size_t... Extents>class extents{
    static_assert(cx::detail::md::index_argument<IndexType> && is_same_v<IndexType,remove_cv_t<IndexType>>,
                  "extents index_type must be a cv-unqualified integer other than bool");
    static_assert(((Extents==dynamic_extent || cx::detail::md::static_fits<IndexType>(Extents)) && ...),
                  "static extent is not representable in index_type");
public:
    using index_type=IndexType;
    using size_type=make_unsigned_t<index_type>;
    using rank_type=size_t;
    static constexpr rank_type rank()noexcept{return sizeof...(Extents);}
    static constexpr rank_type rank_dynamic()noexcept{return (size_t(0)+...+(Extents==dynamic_extent?size_t(1):size_t(0)));}
private:
    [[no_unique_address]] array<index_type,rank_dynamic()> dynamic_{};
    template<class OtherIndex,size_t... Other>static constexpr bool compatible()noexcept{
        if constexpr(sizeof...(Other)!=rank())return false;
        else{
            constexpr size_t own[]={Extents...,0},other[]={Other...,0};
            for(size_t i=0;i<rank();++i)
                if(own[i]!=dynamic_extent && other[i]!=dynamic_extent && own[i]!=other[i])return false;
            return true;
        }
    }
    template<class OtherIndex,size_t... Other>static constexpr bool conversion_explicit()noexcept{
        if constexpr(sizeof...(Other)==rank()){
            constexpr size_t own[]={Extents...,0},other[]={Other...,0};
            for(size_t i=0;i<rank();++i)if(own[i]!=dynamic_extent && other[i]==dynamic_extent)return true;
        }
        return numeric_limits<OtherIndex>::digits>numeric_limits<index_type>::digits;
    }
    template<size_t N>constexpr void assign(const array<index_type,N>& values)noexcept{
        if constexpr(N==rank()){
            size_t dynamic=0;
            for(size_t i=0;i<rank();++i){
                if(static_extent(i)==dynamic_extent)dynamic_[dynamic++]=values[i];
                else if(values[i]!=static_cast<index_type>(static_extent(i)))cx::detail::md::failure();
            }
        }else for(size_t i=0;i<rank_dynamic();++i)dynamic_[i]=values[i];
    }
public:
    constexpr extents()noexcept=default;
    template<class... I>requires((sizeof...(I)==rank_dynamic() || sizeof...(I)==rank()) &&
                                 (cx::detail::md::index_argument<I> && ...))
    constexpr explicit extents(I... values)noexcept{
        assign(array<index_type,sizeof...(I)>{cx::detail::md::cast<index_type>(values)...});
    }
    template<class I,size_t N>requires((N==rank_dynamic() || N==rank()) && cx::detail::md::index_argument<I>)
    constexpr explicit(N!=rank_dynamic()) extents(const array<I,N>& values)noexcept{
        array<index_type,N> converted{};
        for(size_t i=0;i<N;++i)converted[i]=cx::detail::md::cast<index_type>(values[i]);
        assign(converted);
    }
    template<class I,size_t N>requires((N==rank_dynamic() || N==rank()) && cx::detail::md::index_argument<I>)
    constexpr explicit(N!=rank_dynamic()) extents(span<I,N> values)noexcept{
        array<index_type,N> converted{};
        for(size_t i=0;i<N;++i)converted[i]=cx::detail::md::cast<index_type>(values[i]);
        assign(converted);
    }
    template<class I,size_t... Other>requires(compatible<I,Other...>())
    constexpr explicit(conversion_explicit<I,Other...>()) extents(const extents<I,Other...>& other)noexcept{
        array<index_type,rank()> values{};
        for(size_t i=0;i<rank();++i)values[i]=cx::detail::md::cast<index_type>(other.extent(i));
        assign(values);
    }
    static constexpr size_t static_extent(rank_type dimension)noexcept{
        if(dimension>=rank())cx::detail::md::failure();
        constexpr size_t values[]={Extents...,0};return values[dimension];
    }
    constexpr index_type extent(rank_type dimension)const noexcept{
        const auto fixed=static_extent(dimension);
        if(fixed!=dynamic_extent)return static_cast<index_type>(fixed);
        size_t dynamic=0;
        for(size_t i=0;i<dimension;++i)if(static_extent(i)==dynamic_extent)++dynamic;
        return dynamic_[dynamic];
    }
};
template<class IndexType,size_t Rank>
using dextents=typename cx::detail::md::dynamic_extents<IndexType,make_index_sequence<Rank>>::type;
template<class... I>requires((cx::detail::md::index_argument<I> && ...))
explicit extents(I...)->extents<size_t,((void)sizeof(I),dynamic_extent)...>;
template<class I,size_t... A,class J,size_t... B>requires(sizeof...(A)==sizeof...(B))
constexpr bool operator==(const extents<I,A...>& left,const extents<J,B...>& right)noexcept{
    for(size_t i=0;i<sizeof...(A);++i)
        if(left.extent(i)!=right.extent(i))return false;
    return true;
}
}
namespace cx::detail::md{
template<class>inline constexpr bool is_extents=false;
template<class I,std::size_t... E>inline constexpr bool is_extents<std::extents<I,E...>> = true;
template<class E>constexpr bool empty(const E& shape)noexcept{
    for(std::size_t i=0;i<E::rank();++i)if(shape.extent(i)==0)return true;return false;
}
template<class I,class E>constexpr I product(const E& shape,std::size_t first,std::size_t last)noexcept{
    for(auto i=first;i<last;++i)if(shape.extent(i)==0)return I(0);
    I value=1;
    for(auto i=first;i<last;++i)value=multiply(value,cast<I>(shape.extent(i)));
    return value;
}
template<class E,class... I>requires(sizeof...(I)==E::rank() && (index_argument<I> && ...))
constexpr auto indices(const E& shape,I... supplied)noexcept{
    using Index=typename E::index_type;
    std::array<Index,E::rank()> values{cast<Index>(supplied)...};
    for(std::size_t i=0;i<E::rank();++i)if(values[i]>=shape.extent(i))failure();
    return values;
}
}
