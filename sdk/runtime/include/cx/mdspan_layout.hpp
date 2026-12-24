// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/mdspan_layout.hpp requires the freestanding SDK; use <mdspan> when hosted"
#endif
#include "mdspan_extents.hpp"
namespace std{
struct layout_right{template<class Extents>class mapping;};
struct layout_left{template<class Extents>class mapping;};
struct layout_stride{template<class Extents>class mapping;};
}
namespace cx::detail::md{
template<class M>inline constexpr bool known_mapping=[]{
    if constexpr(requires(const M& value){
        typename M::extents_type;typename M::layout_type;
        value.extents();value.required_span_size();value.stride(std::size_t(0));
    })return is_extents<typename M::extents_type> &&
        (std::is_same_v<typename M::layout_type,std::layout_right> ||
         std::is_same_v<typename M::layout_type,std::layout_left> ||
         std::is_same_v<typename M::layout_type,std::layout_stride>);
    else return false;
}();
template<class M>using mapping_extents=typename M::extents_type;
}
namespace std{
template<class E>class layout_right::mapping{
    static_assert(cx::detail::md::is_extents<E>);
    [[no_unique_address]] E shape_{};
public:
    using extents_type=E;
    using index_type=typename E::index_type;
    using size_type=typename E::size_type;
    using rank_type=typename E::rank_type;
    using layout_type=layout_right;
    constexpr mapping()noexcept{static_cast<void>(required_span_size());}
    constexpr mapping(const E& shape)noexcept:shape_(shape){static_cast<void>(required_span_size());}
    template<class M>requires(cx::detail::md::known_mapping<M> &&
        is_constructible_v<E,typename M::extents_type> &&
        (!is_same_v<typename M::layout_type,layout_left> || E::rank()<=1))
    constexpr explicit(!is_convertible_v<typename M::extents_type,E> ||
        (is_same_v<typename M::layout_type,layout_stride> && E::rank()>0))
    mapping(const M& other)noexcept:shape_(other.extents()){
        static_cast<void>(cx::detail::md::cast<index_type>(other.required_span_size()));
        static_cast<void>(required_span_size());
        if constexpr(is_same_v<typename M::layout_type,layout_stride>)
            for(rank_type r=0;r<E::rank();++r)
                if(cx::detail::md::cast<index_type>(other.stride(r))!=stride(r))cx::detail::md::failure();
    }
    constexpr const E& extents()const noexcept{return shape_;}
    constexpr index_type required_span_size()const noexcept{return cx::detail::md::product<index_type>(shape_,0,E::rank());}
    constexpr index_type stride(rank_type dimension)const noexcept{
        if(dimension>=E::rank())cx::detail::md::failure();
        return cx::detail::md::product<index_type>(shape_,dimension+1,E::rank());
    }
    template<class... I>requires(sizeof...(I)==E::rank() && (cx::detail::md::index_argument<I> && ...))
    constexpr index_type operator()(I... supplied)const noexcept{
        const auto values=cx::detail::md::indices(shape_,supplied...);
        index_type result=0;
        for(rank_type r=0;r<E::rank();++r)
            result=cx::detail::md::add(cx::detail::md::multiply(result,shape_.extent(r)),values[r]);
        return result;
    }
    static constexpr bool is_always_unique()noexcept{return true;}
    static constexpr bool is_always_exhaustive()noexcept{return true;}
    static constexpr bool is_always_strided()noexcept{return true;}
    constexpr bool is_unique()const noexcept{return true;}
    constexpr bool is_exhaustive()const noexcept{return true;}
    constexpr bool is_strided()const noexcept{return true;}
};
template<class E>class layout_left::mapping{
    static_assert(cx::detail::md::is_extents<E>);
    [[no_unique_address]] E shape_{};
public:
    using extents_type=E;
    using index_type=typename E::index_type;
    using size_type=typename E::size_type;
    using rank_type=typename E::rank_type;
    using layout_type=layout_left;
    constexpr mapping()noexcept{static_cast<void>(required_span_size());}
    constexpr mapping(const E& shape)noexcept:shape_(shape){static_cast<void>(required_span_size());}
    template<class M>requires(cx::detail::md::known_mapping<M> &&
        is_constructible_v<E,typename M::extents_type> &&
        (!is_same_v<typename M::layout_type,layout_right> || E::rank()<=1))
    constexpr explicit(!is_convertible_v<typename M::extents_type,E> ||
        (is_same_v<typename M::layout_type,layout_stride> && E::rank()>0))
    mapping(const M& other)noexcept:shape_(other.extents()){
        static_cast<void>(cx::detail::md::cast<index_type>(other.required_span_size()));
        static_cast<void>(required_span_size());
        if constexpr(is_same_v<typename M::layout_type,layout_stride>)
            for(rank_type r=0;r<E::rank();++r)
                if(cx::detail::md::cast<index_type>(other.stride(r))!=stride(r))cx::detail::md::failure();
    }
    constexpr const E& extents()const noexcept{return shape_;}
    constexpr index_type required_span_size()const noexcept{return cx::detail::md::product<index_type>(shape_,0,E::rank());}
    constexpr index_type stride(rank_type dimension)const noexcept{
        if(dimension>=E::rank())cx::detail::md::failure();
        return cx::detail::md::product<index_type>(shape_,0,dimension);
    }
    template<class... I>requires(sizeof...(I)==E::rank() && (cx::detail::md::index_argument<I> && ...))
    constexpr index_type operator()(I... supplied)const noexcept{
        const auto values=cx::detail::md::indices(shape_,supplied...);
        index_type result=0;
        for(rank_type r=E::rank();r>0;--r)
            result=cx::detail::md::add(cx::detail::md::multiply(result,shape_.extent(r-1)),values[r-1]);
        return result;
    }
    static constexpr bool is_always_unique()noexcept{return true;}
    static constexpr bool is_always_exhaustive()noexcept{return true;}
    static constexpr bool is_always_strided()noexcept{return true;}
    constexpr bool is_unique()const noexcept{return true;}
    constexpr bool is_exhaustive()const noexcept{return true;}
    constexpr bool is_strided()const noexcept{return true;}
};
template<class E>class layout_stride::mapping{
    static_assert(cx::detail::md::is_extents<E>);
    [[no_unique_address]] E shape_{};
    array<typename E::index_type,E::rank()> strides_{};
    constexpr void require()const noexcept{
        for(size_t i=0;i<E::rank();++i)if(strides_[i]<=0)cx::detail::md::failure();
        static_cast<void>(required_span_size());
        if(cx::detail::md::empty(shape_))return;
        array<size_t,E::rank()> order{};
        for(size_t i=0;i<E::rank();++i)order[i]=i;
        for(size_t i=0;i<E::rank();++i)for(size_t j=i+1;j<E::rank();++j)
            if(strides_[order[j]]<strides_[order[i]])std::swap(order[i],order[j]);
        for(size_t i=1;i<E::rank();++i){
            const auto before=order[i-1],current=order[i];
            const auto minimum=cx::detail::md::multiply(strides_[before],shape_.extent(before));
            if(strides_[current]<minimum)cx::detail::md::failure();
        }
    }
public:
    using extents_type=E;
    using index_type=typename E::index_type;
    using size_type=typename E::size_type;
    using rank_type=typename E::rank_type;
    using layout_type=layout_stride;
    constexpr mapping()noexcept{
        layout_right::mapping<E> contiguous(shape_);
        for(rank_type r=0;r<E::rank();++r)strides_[r]=contiguous.stride(r);
    }
    template<class I>requires(cx::detail::md::index_argument<I>)
    constexpr mapping(const E& shape,const array<I,E::rank()>& strides)noexcept:shape_(shape){
        for(rank_type r=0;r<E::rank();++r)strides_[r]=cx::detail::md::cast<index_type>(strides[r]);
        require();
    }
    template<class I>requires(cx::detail::md::index_argument<I>)
    constexpr mapping(const E& shape,span<I,E::rank()> strides)noexcept:shape_(shape){
        for(rank_type r=0;r<E::rank();++r)strides_[r]=cx::detail::md::cast<index_type>(strides[r]);
        require();
    }
    template<class M>requires(cx::detail::md::known_mapping<M> && is_constructible_v<E,typename M::extents_type>)
    constexpr explicit(!is_convertible_v<typename M::extents_type,E>) mapping(const M& other)noexcept:shape_(other.extents()){
        static_cast<void>(cx::detail::md::cast<index_type>(other.required_span_size()));
        for(rank_type r=0;r<E::rank();++r)strides_[r]=cx::detail::md::cast<index_type>(other.stride(r));
        require();
    }
    constexpr const E& extents()const noexcept{return shape_;}
    constexpr array<index_type,E::rank()> strides()const noexcept{return strides_;}
    constexpr index_type stride(rank_type dimension)const noexcept{
        if(dimension>=E::rank())cx::detail::md::failure();return strides_[dimension];
    }
    constexpr index_type required_span_size()const noexcept{
        if(cx::detail::md::empty(shape_))return 0;
        index_type result=1;
        for(rank_type r=0;r<E::rank();++r)
            result=cx::detail::md::add(result,cx::detail::md::multiply(index_type(shape_.extent(r)-1),strides_[r]));
        return result;
    }
    template<class... I>requires(sizeof...(I)==E::rank() && (cx::detail::md::index_argument<I> && ...))
    constexpr index_type operator()(I... supplied)const noexcept{
        const auto values=cx::detail::md::indices(shape_,supplied...);
        index_type result=0;
        for(rank_type r=0;r<E::rank();++r)
            result=cx::detail::md::add(result,cx::detail::md::multiply(values[r],strides_[r]));
        return result;
    }
    static constexpr bool is_always_unique()noexcept{return true;}
    static constexpr bool is_always_exhaustive()noexcept{return false;}
    static constexpr bool is_always_strided()noexcept{return true;}
    constexpr bool is_unique()const noexcept{return true;}
    constexpr bool is_exhaustive()const noexcept{
        return required_span_size()==cx::detail::md::product<index_type>(shape_,0,E::rank());
    }
    constexpr bool is_strided()const noexcept{return true;}
};
template<class L,class R>requires(cx::detail::md::known_mapping<L> && cx::detail::md::known_mapping<R> &&
    cx::detail::md::mapping_extents<L>::rank()==cx::detail::md::mapping_extents<R>::rank())
constexpr bool operator==(const L& left,const R& right)noexcept{
    if(!(left.extents()==right.extents()))return false;
    if constexpr(is_same_v<typename L::layout_type,typename R::layout_type> &&
        !is_same_v<typename L::layout_type,layout_stride>)return true;
    for(size_t r=0;r<cx::detail::md::mapping_extents<L>::rank();++r)
        if(left.stride(r)!=right.stride(r))return false;
    return true;
}
}
