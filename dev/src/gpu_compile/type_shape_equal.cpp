#include "gpu_compile/type_shape_equal.hpp"

namespace cxc { namespace gpu_compile {

Outcome<std::vector<TypeShapeEquality>> type_shape_equal_cpu(TypeShapeBatch const& batch) {
    Outcome<std::vector<TypeShapeEquality>> out;
    out.used = Device::cpu;
    out.value.reserve(batch.pairs.size());
    auto const view = type_shape_detail::view(batch);
    for (auto const& pair : batch.pairs)
        out.value.push_back(type_shape_detail::compare(view, pair));
    return out;
}

// The CUDA translation unit supplies this entry for CUDA-enabled builds.
#if !defined(CXC_GPU_CUDA) && !defined(CXC_TYPE_SHAPE_CUDA)
Outcome<std::vector<TypeShapeEquality>> type_shape_equal_gpu(TypeShapeBatch const&) {
    Outcome<std::vector<TypeShapeEquality>> out;
    out.used = Device::gpu;
    out.error = "type shape CUDA backend is not built";
    return out;
}
#endif

Outcome<std::vector<TypeShapeEquality>> type_shape_equal(TypeShapeBatch const& batch, Device requested) {
    if (requested == Device::cpu) return type_shape_equal_cpu(batch);
    auto result = type_shape_equal_gpu(batch);
    if (requested == Device::automatic && !result) return type_shape_equal_cpu(batch);
    return result;
}

} } // namespace cxc::gpu_compile
