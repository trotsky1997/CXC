#include "integer_block_codegen.hpp"
#include <cuda_runtime.h>
#include <limits>
namespace gpu_compile {
namespace {
__global__ void integer_blocks(const IntegerBlockIR* inputs,IntegerBlockCode* outputs,std::size_t count) {
    const std::size_t index=std::size_t(blockIdx.x)*blockDim.x+threadIdx.x;
    if(index<count) outputs[index]=encode_integer_block(inputs[index]);
}
}
Status encode_integer_block_batch_cuda(const IntegerBlockIR* input,IntegerBlockCode* output,std::size_t count) noexcept {
    if(!count) return Status::Ok;
    if(!input||!output||count>65536) return Status::InvalidArgument;
    IntegerBlockIR* device_in=nullptr;
    IntegerBlockCode* device_out=nullptr;
    bool ok=cudaMalloc(reinterpret_cast<void**>(&device_in),count*sizeof(IntegerBlockIR))==cudaSuccess;
    if(ok) ok=cudaMalloc(reinterpret_cast<void**>(&device_out),count*sizeof(IntegerBlockCode))==cudaSuccess;
    if(ok) ok=cudaMemcpy(device_in,input,count*sizeof(IntegerBlockIR),cudaMemcpyHostToDevice)==cudaSuccess;
    if(ok) {
        integer_blocks<<<unsigned((count+127)/128),128>>>(device_in,device_out,count);
        ok=cudaGetLastError()==cudaSuccess&&cudaDeviceSynchronize()==cudaSuccess;
    }
    if(ok) ok=cudaMemcpy(output,device_out,count*sizeof(IntegerBlockCode),cudaMemcpyDeviceToHost)==cudaSuccess;
    if(device_out) cudaFree(device_out);
    if(device_in) cudaFree(device_in);
    return ok?Status::Ok:Status::CudaFailure;
}
}
