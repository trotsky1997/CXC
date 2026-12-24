#include "integer_compare_select_codegen.hpp"
#include <cuda_runtime.h>
#include <limits>
#include <algorithm>
namespace cxc::gpu_compile {
namespace {
__global__ void encode_kernel(const IntegerCompareSelectIR* inputs,CompareCode* outputs,std::size_t count){
 const auto stride=std::size_t(gridDim.x)*blockDim.x;
 for(auto i=std::size_t(blockIdx.x)*blockDim.x+threadIdx.x;i<count;i+=stride)
    outputs[i]=encode_integer_compare_select(inputs[i]);
}
}
CompareStatus encode_integer_compare_select_batch_cuda(const IntegerCompareSelectIR* inputs,CompareCode* outputs,std::size_t count) noexcept{
 if(!count)return CompareStatus::ok;
 if(!inputs||!outputs||count>std::numeric_limits<std::size_t>::max()/sizeof(IntegerCompareSelectIR)||
    count>std::numeric_limits<std::size_t>::max()/sizeof(CompareCode))return CompareStatus::invalid_argument;
 IntegerCompareSelectIR* a=nullptr;CompareCode* b=nullptr;
 auto error=cudaMalloc(reinterpret_cast<void**>(&a),count*sizeof(IntegerCompareSelectIR));
 if(error==cudaSuccess)error=cudaMalloc(reinterpret_cast<void**>(&b),count*sizeof(CompareCode));
 if(error==cudaSuccess)error=cudaMemcpy(a,inputs,count*sizeof(IntegerCompareSelectIR),cudaMemcpyHostToDevice);
 if(error==cudaSuccess){
    auto blocks=unsigned(std::min<std::size_t>(65535,1+(count-1)/256));
    encode_kernel<<<blocks,256>>>(a,b,count);error=cudaGetLastError();
 }
 if(error==cudaSuccess)error=cudaMemcpy(outputs,b,count*sizeof(CompareCode),cudaMemcpyDeviceToHost);
 if(b)cudaFree(b);if(a)cudaFree(a);
 return error==cudaSuccess?CompareStatus::ok:CompareStatus::cuda_failure;
}
}
