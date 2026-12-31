// SPDX-License-Identifier: Apache-2.0
#include "cx/tensor/layout.hpp"
#include <limits>

int main() {
    using namespace cx::tensor;
    auto layout=contiguous_layout(DType::f32,Shape{2,3,4});
    if (!layout || layout->shape.size()!=3 || layout->strides.size()!=3 || !is_contiguous(*layout)) return 1;
    if (layout->strides[0]!=48 || layout->strides[1]!=16 || layout->strides[2]!=4) return 2;
    auto bytes=required_bytes(*layout);
    if (!bytes || *bytes!=96) return 3;
    auto zero=elements(Shape{0,2,4});
    if (!zero || *zero!=0) return 4;
    auto overflow=elements(Shape{std::numeric_limits<std::size_t>::max(),2});
    if (overflow || overflow.error().code!=ErrorCode::overflow ||
        overflow.error().message!="element count overflow") return 5;
    auto rejected=contiguous_layout(DType::f64,Shape(max_rank+1,1));
    if (rejected || rejected.error().code!=ErrorCode::invalid_shape ||
        rejected.error().message!="rank exceeds maximum") return 6;
    layout=rejected;
    if (layout || layout.error().message!="rank exceeds maximum") return 7;
    return 42;
}
