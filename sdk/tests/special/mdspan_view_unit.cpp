// SPDX-License-Identifier: Apache-2.0
#include <mdspan>
#include <array>
#include <span>
#include <type_traits>
#include <limits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct Base{int value;};
struct Derived:Base{int extra;};
struct OffsetAccessor{
    using element_type=int;
    using reference=int&;
    struct data_handle_type{int* data;std::size_t start;};
    using offset_policy=OffsetAccessor;
    int* accesses=nullptr;
    constexpr reference access(data_handle_type handle,std::size_t offset)const noexcept{
        if(accesses)++*accesses;return handle.data[handle.start+offset];
    }
    constexpr data_handle_type offset(data_handle_type handle,std::size_t amount)const noexcept{
        return {handle.data,handle.start+amount};
    }
};
using Fixed=std::mdspan<int,std::extents<std::size_t,2,3>>;
static_assert(std::is_trivially_copyable_v<Fixed>);
static_assert(!std::is_default_constructible_v<Fixed>);
static_assert(!std::is_constructible_v<std::default_accessor<Base>,std::default_accessor<Derived>>);
static_assert(std::is_constructible_v<std::default_accessor<const int>,std::default_accessor<int>>);
constexpr bool constant_view(){
    int values[6]={};
    Fixed view(values);view[1,2]=7;
    return view(1,2)==7 && view.size()==6 && view.stride(0)==3;
}
static_assert(constant_view());
struct BorrowedObject{int* destroyed;~BorrowedObject(){++*destroyed;}};
int main(){
    int values[6]={1,2,3,4,5,6};
    std::mdspan view(values,2,3);
    static_assert(std::is_same_v<decltype(view),std::mdspan<int,std::dextents<std::size_t,2>>>);
    expect(view.rank()==2 && view.extent(0)==2 && view.extent(1)==3 && view.size()==6);
    view[1,2]=42;expect(values[5]==42 && view.required_span_size()==6);
    std::array<int,2> index{1,2};
    expect(view[index]==42 && view[std::span<const int,2>(index)]==42);
    std::mdspan<const int,std::extents<std::size_t,2,3>> fixed(view);
    std::mdspan<const int,std::dextents<std::size_t,2>> widened=fixed;
    expect(fixed[1,2]==42 && widened.data_handle()==values);
    std::mdspan one(values);
    static_assert(decltype(one)::rank()==1 && decltype(one)::static_extent(0)==6);
    expect(one[5]==42);
    int scalar_value=3;
    std::mdspan scalar(&scalar_value);
    static_assert(decltype(scalar)::rank()==0);
    scalar()=5;expect(scalar[std::array<int,0>{}]==5 && scalar.size()==1 && !scalar.empty());
    int columns[6]={1,2,3,4,5,6};
    std::mdspan<int,std::extents<std::size_t,2,3>,std::layout_left> left(columns);
    expect(left[0,1]==3 && left[1,0]==2 && left.stride(1)==2);
    int padded[8]={-1,-1,-1,-1,-1,-1,-1,-1};
    using Shape=std::extents<std::size_t,2,3>;
    std::layout_stride::mapping<Shape> mapping(Shape{},std::array<std::size_t,2>{5,1});
    std::mdspan<int,Shape,std::layout_stride> window(padded,mapping);
    window[1,2]=9;expect(padded[7]==9 && padded[3]==-1 && padded[4]==-1);
    expect(window.size()==6 && window.required_span_size()==8 && !window.is_exhaustive());
    int custom_values[10]={};int accesses=0;
    std::mdspan<int,Shape,std::layout_right,OffsetAccessor> custom(
        OffsetAccessor::data_handle_type{custom_values,2},std::layout_right::mapping<Shape>{},OffsetAccessor{&accesses});
    custom[1,1]=11;expect(custom_values[6]==11 && accesses==1);
    auto copy=view;
    int different[6]={};
    std::mdspan other(different,3,2);
    using std::swap;swap(copy,other);
    expect(copy.extent(0)==3 && copy.data_handle()==different && other.data_handle()==values);
    std::mdspan<int,std::dextents<std::size_t,2>> default_empty;
    expect(default_empty.empty() && default_empty.size()==0 && default_empty.data_handle()==nullptr);
    std::mdspan<int,std::extents<std::size_t,0,4>> static_empty(nullptr);
    expect(static_empty.empty() && static_empty.required_span_size()==0);
    std::dextents<std::size_t,3> huge(0,std::numeric_limits<std::size_t>::max(),std::numeric_limits<std::size_t>::max());
    std::mdspan<int,decltype(huge)> no_storage(nullptr,huge);
    expect(no_storage.empty() && no_storage.size()==0);
    int destroyed=0;
    {
        BorrowedObject objects[2]={{&destroyed},{&destroyed}};
        {std::mdspan borrowed(objects);auto shared=borrowed;static_cast<void>(shared);}
        expect(destroyed==0);
    }
    expect(destroyed==2);
    return finish();
}
