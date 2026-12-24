#include "float_minmax_codegen.hpp"
#include <cuda_runtime.h>
#include <limits>
#include <algorithm>
namespace gpu_compile {
namespace {
__global__ void encode_kernel(const FloatMinmaxIR* inputs,Code* outputs,std::size_t count){
 const auto stride=std::size_t(gridDim.x)*blockDim.x;
 for(auto i=std::size_t(blockIdx.x)*blockDim.x+threadIdx.x;i<count;i+=stride)
    outputs[i]=encode_float_minmax(inputs[i]);
}
}
Status encode_float_minmax_batch_cuda(const FloatMinmaxIR* inputs,Code* outputs,std::size_t count) noexcept{
 if(!count)return Status::Ok;
 if(!inputs||!outputs||count>std::numeric_limits<std::size_t>::max()/sizeof(FloatMinmaxIR)||
    count>std::numeric_limits<std::size_t>::max()/sizeof(Code))return Status::InvalidArgument;
 FloatMinmaxIR* a=nullptr;Code* b=nullptr;
 auto error=cudaMalloc(reinterpret_cast<void**>(&a),count*sizeof(FloatMinmaxIR));
 if(error==cudaSuccess)error=cudaMalloc(reinterpret_cast<void**>(&b),count*sizeof(Code));
 if(error==cudaSuccess)error=cudaMemcpy(a,inputs,count*sizeof(FloatMinmaxIR),cudaMemcpyHostToDevice);
 if(error==cudaSuccess){
    auto blocks=unsigned(std::min<std::size_t>(65535,1+(count-1)/256));
    encode_kernel<<<blocks,256>>>(a,b,count);error=cudaGetLastError();
 }
 if(error==cudaSuccess)error=cudaMemcpy(outputs,b,count*sizeof(Code),cudaMemcpyDeviceToHost);
 if(b)cudaFree(b);if(a)cudaFree(a);
 return error==cudaSuccess?Status::Ok:Status::CudaFailure;
}
}
