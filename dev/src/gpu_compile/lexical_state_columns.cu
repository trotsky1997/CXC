#include "lexical_state_columns_detail.hpp"
#include <cuda_runtime.h>
#include <algorithm>
#include <string>
namespace cxc { namespace gpu_compile {
namespace {
using namespace lexical_detail;
struct Memory {void* p=nullptr;~Memory(){if(p)cudaFree(p);}};
__global__ void summaries(const char* source,std::size_t n,std::size_t chunk,std::size_t chunks,Mode* transitions){
    const auto stride=static_cast<std::size_t>(blockDim.x)*gridDim.x;
    for(std::size_t i=static_cast<std::size_t>(blockIdx.x)*blockDim.x+threadIdx.x;i<chunks*mode_count;i+=stride){
        const auto start=(i/mode_count)*chunk;
        const auto length=chunk<n-start?chunk:n-start;
        Mode mode=static_cast<Mode>(i%mode_count);
        for(std::size_t byte=start;byte<start+length;++byte)mode=step(source,n,byte,mode).next;
        transitions[i]=mode;
    }
}
__global__ void colors(const char* source,std::size_t n,std::size_t chunk,std::size_t chunks,const Mode* initial,LexicalState* output){
    const auto stride=static_cast<std::size_t>(blockDim.x)*gridDim.x;
    for(std::size_t i=static_cast<std::size_t>(blockIdx.x)*blockDim.x+threadIdx.x;i<chunks;i+=stride){
        const auto start=i*chunk;
        const auto length=chunk<n-start?chunk:n-start;
        Mode mode=initial[i];
        for(std::size_t byte=start;byte<start+length;++byte){const auto s=step(source,n,byte,mode);mode=s.next;output[byte]=s.color;}
    }
}
}
Outcome<LexicalStateColumns> lexical_state_columns_gpu(const std::string& source,std::size_t chunk){
    Outcome<LexicalStateColumns> out;out.used=Device::gpu;
    if(!chunk){out.error="lexical state block size must be positive";return out;}
    if(source.empty())return out;
    const auto chunks=1+(source.size()-1)/chunk;
    if(chunks>SIZE_MAX/mode_count){out.error="lexical summary size overflow";return out;}
    const auto total=chunks*mode_count;
    std::vector<Mode> host(total),initial(chunks);
    Memory bytes,summary,starts,output;
    auto call=[&](cudaError_t status,const char* operation){
        if(status==cudaSuccess)return true;out.error=std::string(operation)+": "+cudaGetErrorString(status);return false;
    };
    if(!call(cudaMalloc(&bytes.p,source.size()),"allocate source")||
       !call(cudaMalloc(&summary.p,total*sizeof(Mode)),"allocate transitions")||
       !call(cudaMalloc(&starts.p,chunks*sizeof(Mode)),"allocate carry")||
       !call(cudaMalloc(&output.p,source.size()*sizeof(LexicalState)),"allocate lexical columns")||
       !call(cudaMemcpy(bytes.p,source.data(),source.size(),cudaMemcpyHostToDevice),"upload source"))return out;
    constexpr unsigned threads=128;
    auto blocks=[&](std::size_t count){return static_cast<unsigned>(std::min<std::size_t>(65535,1+(count-1)/threads));};
    summaries<<<blocks(total),threads>>>(static_cast<const char*>(bytes.p),source.size(),chunk,chunks,static_cast<Mode*>(summary.p));
    if(!call(cudaGetLastError(),"lexical summary kernel")||
       !call(cudaMemcpy(host.data(),summary.p,total*sizeof(Mode),cudaMemcpyDeviceToHost),"download transitions"))return out;
    Mode carry=normal;
    for(std::size_t i=0;i<chunks;++i){initial[i]=carry;carry=host[i*mode_count+carry];}
    if(!call(cudaMemcpy(starts.p,initial.data(),chunks*sizeof(Mode),cudaMemcpyHostToDevice),"upload carry"))return out;
    colors<<<blocks(chunks),threads>>>(static_cast<const char*>(bytes.p),source.size(),chunk,chunks,
        static_cast<const Mode*>(starts.p),static_cast<LexicalState*>(output.p));
    out.value.states.resize(source.size());
    if(!call(cudaGetLastError(),"lexical colors kernel")||
       !call(cudaMemcpy(out.value.states.data(),output.p,source.size()*sizeof(LexicalState),cudaMemcpyDeviceToHost),"download lexical states"))return out;
    lexical_detail::note_unsupported(source,out.value);return out;
}
} }
