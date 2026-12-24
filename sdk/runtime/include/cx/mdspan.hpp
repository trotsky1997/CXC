// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/mdspan.hpp requires the freestanding SDK; use <mdspan> when hosted"
#endif
#ifndef _GLIBCXX_MDSPAN
#define _GLIBCXX_MDSPAN 1
#endif
#include "mdspan_layout.hpp"
namespace std{
template<class ElementType>struct default_accessor{
    static_assert(is_object_v<ElementType> && !is_array_v<ElementType> && !is_abstract_v<ElementType>);
    using offset_policy=default_accessor;
    using element_type=ElementType;
    using reference=element_type&;
    using data_handle_type=element_type*;
    constexpr default_accessor()noexcept=default;
    template<class Other>requires is_convertible_v<Other(*)[],element_type(*)[]>
    constexpr default_accessor(default_accessor<Other>)noexcept{}
    constexpr reference access(data_handle_type pointer,size_t index)const noexcept{
        if(!pointer || index>__PTRDIFF_MAX__/sizeof(element_type))cx::detail::md::failure();
        return pointer[index];
    }
    constexpr data_handle_type offset(data_handle_type pointer,size_t index)const noexcept{
        if((!pointer && index) || index>__PTRDIFF_MAX__/sizeof(element_type))cx::detail::md::failure();
        return index?pointer+index:pointer;
    }
};
}
namespace cx::detail::md{
template<class>inline constexpr bool default_access=false;
template<class T>inline constexpr bool default_access<std::default_accessor<T>> = true;
}
namespace std{
template<class ElementType,class Extents,class LayoutPolicy=layout_right,class AccessorPolicy=default_accessor<ElementType>>
class mdspan{
public:
    using extents_type=Extents;
    using layout_type=LayoutPolicy;
    using accessor_type=AccessorPolicy;
    using mapping_type=typename layout_type::template mapping<extents_type>;
    using element_type=ElementType;
    using value_type=remove_cv_t<element_type>;
    using index_type=typename extents_type::index_type;
    using size_type=typename extents_type::size_type;
    using rank_type=typename extents_type::rank_type;
    using data_handle_type=typename accessor_type::data_handle_type;
    using reference=typename accessor_type::reference;
    static_assert(cx::detail::md::is_extents<extents_type>);
    static_assert(is_object_v<element_type> && !is_array_v<element_type> && !is_abstract_v<element_type>);
    static_assert(is_same_v<element_type,typename accessor_type::element_type>);
    static constexpr rank_type rank()noexcept{return extents_type::rank();}
    static constexpr rank_type rank_dynamic()noexcept{return extents_type::rank_dynamic();}
    static constexpr size_t static_extent(rank_type dimension)noexcept{return extents_type::static_extent(dimension);}
private:
    data_handle_type pointer_{};
    [[no_unique_address]] mapping_type map_{};
    [[no_unique_address]] accessor_type accessor_{};
    constexpr void require_storage()const noexcept{
        const auto count=cx::detail::md::cast<size_t>(map_.required_span_size());
        static_cast<void>(size());
        if constexpr(cx::detail::md::default_access<accessor_type>){
            if(count>__PTRDIFF_MAX__/sizeof(element_type) || (count && !pointer_))cx::detail::md::failure();
        }
    }
    template<size_t... N>
    constexpr reference mapped(const array<index_type,rank()>& indices,index_sequence<N...>)const{
        return accessor_.access(pointer_,cx::detail::md::cast<size_t>(map_(indices[N]...)));
    }
    template<class Sequence,size_t... N>
    constexpr reference from_sequence(const Sequence& supplied,index_sequence<N...>)const{
        return (*this)(supplied[N]...);
    }
public:
    constexpr mdspan()requires(rank_dynamic()>0 && is_default_constructible_v<data_handle_type> &&
        is_default_constructible_v<mapping_type> && is_default_constructible_v<accessor_type>)=default;
    constexpr mdspan(const mdspan&)=default;
    constexpr mdspan(mdspan&&)=default;
    constexpr mdspan& operator=(const mdspan&)=default;
    constexpr mdspan& operator=(mdspan&&)=default;
    template<class... I>requires((sizeof...(I)==rank_dynamic() || sizeof...(I)==rank()) &&
        (cx::detail::md::index_argument<I> && ...) &&
        is_constructible_v<mapping_type,extents_type> && is_default_constructible_v<accessor_type>)
    constexpr explicit mdspan(data_handle_type pointer,I... extents)
        :pointer_(std::move(pointer)),map_(extents_type(extents...)){require_storage();}
    template<class I,size_t N>requires((N==rank_dynamic() || N==rank()) && cx::detail::md::index_argument<I> &&
        is_constructible_v<mapping_type,extents_type> && is_default_constructible_v<accessor_type>)
    constexpr explicit(N!=rank_dynamic()) mdspan(data_handle_type pointer,const array<I,N>& extents)
        :pointer_(std::move(pointer)),map_(extents_type(extents)){require_storage();}
    template<class I,size_t N>requires((N==rank_dynamic() || N==rank()) && cx::detail::md::index_argument<I> &&
        is_constructible_v<mapping_type,extents_type> && is_default_constructible_v<accessor_type>)
    constexpr explicit(N!=rank_dynamic()) mdspan(data_handle_type pointer,span<I,N> extents)
        :pointer_(std::move(pointer)),map_(extents_type(extents)){require_storage();}
    constexpr mdspan(data_handle_type pointer,const extents_type& extents)
        requires(is_constructible_v<mapping_type,extents_type> && is_default_constructible_v<accessor_type>)
        :pointer_(std::move(pointer)),map_(extents){require_storage();}
    constexpr mdspan(data_handle_type pointer,const mapping_type& mapping)
        requires is_default_constructible_v<accessor_type>
        :pointer_(std::move(pointer)),map_(mapping){require_storage();}
    constexpr mdspan(data_handle_type pointer,const mapping_type& mapping,const accessor_type& accessor)
        :pointer_(std::move(pointer)),map_(mapping),accessor_(accessor){require_storage();}
    template<class OtherElement,class OtherExtents,class OtherLayout,class OtherAccessor>
        requires(is_constructible_v<mapping_type,typename mdspan<OtherElement,OtherExtents,OtherLayout,OtherAccessor>::mapping_type> &&
                 is_constructible_v<accessor_type,const OtherAccessor&> &&
                 is_constructible_v<data_handle_type,const typename OtherAccessor::data_handle_type&>)
    constexpr explicit(!is_convertible_v<typename mdspan<OtherElement,OtherExtents,OtherLayout,OtherAccessor>::mapping_type,mapping_type> ||
                       !is_convertible_v<const OtherAccessor&,accessor_type>)
    mdspan(const mdspan<OtherElement,OtherExtents,OtherLayout,OtherAccessor>& other)
        :pointer_(other.data_handle()),map_(other.mapping()),accessor_(other.accessor()){require_storage();}
    template<class... I>requires(sizeof...(I)==rank() && (cx::detail::md::index_argument<I> && ...))
    constexpr reference operator()(I... supplied)const{
        return mapped(cx::detail::md::indices(extents(),supplied...),make_index_sequence<rank()>{});
    }
    template<class... I>requires(sizeof...(I)==rank() && (cx::detail::md::index_argument<I> && ...))
    constexpr reference operator[](I... supplied)const{return (*this)(supplied...);}
    template<class I>requires(cx::detail::md::index_argument<I>)
    constexpr reference operator[](const array<I,rank()>& supplied)const{
        return from_sequence(supplied,make_index_sequence<rank()>{});
    }
    template<class I>requires(cx::detail::md::index_argument<I>)
    constexpr reference operator[](span<I,rank()> supplied)const{
        return from_sequence(supplied,make_index_sequence<rank()>{});
    }
    constexpr index_type extent(rank_type dimension)const noexcept{return extents().extent(dimension);}
    constexpr const extents_type& extents()const noexcept{return map_.extents();}
    constexpr const data_handle_type& data_handle()const noexcept{return pointer_;}
    constexpr const mapping_type& mapping()const noexcept{return map_;}
    constexpr const accessor_type& accessor()const noexcept{return accessor_;}
    constexpr size_type size()const noexcept{return cx::detail::md::product<size_type>(extents(),0,rank());}
    constexpr bool empty()const noexcept{return cx::detail::md::empty(extents());}
    constexpr index_type required_span_size()const noexcept{return map_.required_span_size();}
    static constexpr bool is_always_unique()noexcept{return mapping_type::is_always_unique();}
    static constexpr bool is_always_exhaustive()noexcept{return mapping_type::is_always_exhaustive();}
    static constexpr bool is_always_strided()noexcept{return mapping_type::is_always_strided();}
    constexpr bool is_unique()const noexcept{return map_.is_unique();}
    constexpr bool is_exhaustive()const noexcept{return map_.is_exhaustive();}
    constexpr bool is_strided()const noexcept{return map_.is_strided();}
    constexpr index_type stride(rank_type dimension)const noexcept{return map_.stride(dimension);}
    friend constexpr void swap(mdspan& left,mdspan& right)
        noexcept(is_nothrow_swappable_v<data_handle_type> && is_nothrow_swappable_v<mapping_type> && is_nothrow_swappable_v<accessor_type>){
        using std::swap;swap(left.pointer_,right.pointer_);swap(left.map_,right.map_);swap(left.accessor_,right.accessor_);
    }
};
template<class T,size_t N>requires(!is_array_v<T>)
mdspan(T(&)[N])->mdspan<T,extents<size_t,N>>;
template<class Pointer>requires is_pointer_v<remove_reference_t<Pointer>>
mdspan(Pointer&&)->mdspan<remove_pointer_t<remove_reference_t<Pointer>>,extents<size_t>>;
template<class T,class... I>requires(sizeof...(I)>0 && (cx::detail::md::index_argument<I> && ...))
explicit mdspan(T*,I...)->mdspan<T,dextents<size_t,sizeof...(I)>>;
template<class T,class I,size_t N>requires(cx::detail::md::index_argument<I>)
mdspan(T*,const array<I,N>&)->mdspan<T,dextents<size_t,N>>;
template<class T,class I,size_t N>requires(N!=dynamic_extent && cx::detail::md::index_argument<I>)
mdspan(T*,span<I,N>)->mdspan<T,dextents<size_t,N>>;
template<class T,class I,size_t... E>mdspan(T*,const extents<I,E...>&)->mdspan<T,extents<I,E...>>;
template<class T,class Mapping>requires(cx::detail::md::known_mapping<Mapping>)
mdspan(T*,const Mapping&)->mdspan<T,typename Mapping::extents_type,typename Mapping::layout_type>;
template<class Mapping,class Accessor>requires(cx::detail::md::known_mapping<Mapping>)
mdspan(typename Accessor::data_handle_type,const Mapping&,const Accessor&)
    ->mdspan<typename Accessor::element_type,typename Mapping::extents_type,typename Mapping::layout_type,Accessor>;
}
#undef __cpp_lib_mdspan
#define __cpp_lib_mdspan 202207L
