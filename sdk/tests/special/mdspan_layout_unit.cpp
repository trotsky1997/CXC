// SPDX-License-Identifier: Apache-2.0
#include <mdspan>
#include <array>
#include <span>
#include <limits>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using Shape=std::extents<int,2,3>;
constexpr std::layout_right::mapping<Shape> right_static(Shape{});
constexpr std::layout_left::mapping<Shape> left_static(Shape{});
static_assert(right_static(1,2)==5 && left_static(1,2)==5);
static_assert(right_static(0,1)==1 && left_static(0,1)==2);
static_assert(right_static.required_span_size()==6 && right_static.stride(0)==3);
static_assert(left_static.required_span_size()==6 && left_static.stride(1)==2);
static_assert(!std::is_constructible_v<std::layout_right::mapping<Shape>,std::layout_left::mapping<Shape>>);
int main(){
    std::layout_right::mapping<Shape> right;
    std::layout_left::mapping<Shape> left;
    expect(right.is_unique() && right.is_exhaustive() && right.is_strided());
    expect(left.stride(0)==1 && left.stride(1)==2);
    std::layout_stride::mapping<Shape> padded(Shape{},std::array<int,2>{5,1});
    expect(padded(1,2)==7 && padded.required_span_size()==8);
    expect(padded.is_unique() && !padded.is_exhaustive() && padded.strides()[0]==5);
    std::array<int,2> contiguous{3,1};
    std::layout_stride::mapping<Shape> packed(Shape{},std::span<const int,2>(contiguous));
    expect(packed.required_span_size()==6 && packed.is_exhaustive());
    std::layout_right::mapping<Shape> restored(packed);
    expect(restored==right);
    std::layout_stride::mapping<Shape> from_left(left);
    expect(from_left(0,1)==2 && from_left.is_exhaustive() && from_left==left);
    std::layout_left::mapping<Shape> left_restored(from_left);
    expect(left_restored==left);
    using Vector=std::extents<int,4>;
    std::layout_left::mapping<Vector> linear_left;
    std::layout_right::mapping<Vector> linear_right(linear_left);
    expect(linear_right(3)==3);
    using Scalar=std::extents<std::size_t>;
    std::layout_right::mapping<Scalar> scalar;
    std::layout_stride::mapping<Scalar> scalar_stride(Scalar{},std::array<std::size_t,0>{});
    expect(scalar()==0 && scalar.required_span_size()==1);
    expect(scalar_stride()==0 && scalar_stride.required_span_size()==1 && scalar_stride.is_exhaustive());
    std::layout_stride::mapping<std::dextents<std::size_t,2>> defaults;
    expect(defaults.required_span_size()==0 && defaults.is_exhaustive());
    using Huge=std::dextents<std::size_t,3>;
    Huge empty(0,std::numeric_limits<std::size_t>::max(),std::numeric_limits<std::size_t>::max());
    std::layout_right::mapping<Huge> no_storage(empty);
    expect(no_storage.required_span_size()==0 && no_storage.stride(2)==1);
    auto empty_copy=no_storage;expect(empty_copy==no_storage);
    return finish();
}
