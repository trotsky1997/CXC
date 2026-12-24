#include "integer_block_codegen.hpp"
namespace gpu_compile {
IntegerBlockCode encode_integer_block_cpu(const IntegerBlockIR& input) noexcept { return encode_integer_block(input); }
#if !defined(CXC_GPU_CUDA)
Status encode_integer_block_batch_cuda(const IntegerBlockIR*,IntegerBlockCode*,std::size_t) noexcept {
    return Status::CudaFailure;
}
#endif
std::vector<IntegerBlockCode> encode_integer_block_batch(const std::vector<IntegerBlockIR>& inputs,
    cxc::gpu_compile::Device requested,cxc::gpu_compile::Device& used,std::string& error) {
    using cxc::gpu_compile::Device;
    if(inputs.empty()) { used=Device::cpu; error.clear(); return {}; }
    std::vector<IntegerBlockCode> results(inputs.size());
    if(requested!=Device::cpu && encode_integer_block_batch_cuda(inputs.data(),results.data(),inputs.size())==Status::Ok) {
        used=Device::gpu; error.clear(); return results;
    }
    if(requested==Device::gpu) { used=Device::gpu; error="CUDA integer block encoding failed"; return {}; }
    used=Device::cpu; error.clear();
    for(std::size_t i=0;i<inputs.size();++i) results[i]=encode_integer_block_cpu(inputs[i]);
    return results;
}
}
