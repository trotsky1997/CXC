// SPDX-License-Identifier: Apache-2.0
#include <mdspan>
#include <array>
#include <span>
#include <type_traits>
#include <limits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using Mixed=std::extents<int,2,std::dynamic_extent,4>;
static_assert(Mixed::rank()==3 && Mixed::rank_dynamic()==1);
static_assert(Mixed::static_extent(0)==2 && Mixed::static_extent(1)==std::dynamic_extent);
static_assert(std::is_trivially_copyable_v<Mixed>);
static_assert(!std::is_constructible_v<Mixed,int,int>);
static_assert(!std::is_constructible_v<std::extents<int,2,3>,std::extents<int,2,4>>);
static_assert(!std::is_convertible_v<std::dextents<int,2>,std::extents<int,2,3>>);
static_assert(std::is_convertible_v<std::extents<int,2,3>,std::dextents<int,2>>);
static_assert(std::is_same_v<std::dextents<std::size_t,0>,std::extents<std::size_t>>);
constexpr bool static_shapes(){
    Mixed shape(3);
    std::array<int,3> full{2,3,4};
    Mixed same(full);
    return shape.extent(0)==2 && shape.extent(1)==3 && shape.extent(2)==4 && shape==same;
}
static_assert(static_shapes());
int main(){
    Mixed zero;
    expect(zero.extent(0)==2 && zero.extent(1)==0 && zero.extent(2)==4);
    Mixed dynamic(3);
    Mixed full(2,3,4);
    std::array<int,1> only{3};
    Mixed from_array(only);
    std::span<const int,1> sizes(only);
    Mixed from_span(sizes);
    expect(dynamic==full && dynamic==from_array && dynamic==from_span);
    std::dextents<unsigned,3> widening(dynamic);
    expect(widening.extent(0)==2 && widening.extent(1)==3 && widening.extent(2)==4);
    std::extents<int,2,3,4> fixed(widening);
    expect(fixed==dynamic);
    std::extents deduced(2,3);
    static_assert(std::is_same_v<decltype(deduced),std::dextents<std::size_t,2>>);
    expect(deduced.extent(0)==2 && deduced.extent(1)==3);
    std::extents<std::size_t> scalar;
    expect(scalar.rank()==0 && scalar.rank_dynamic()==0);
    return finish();
}
