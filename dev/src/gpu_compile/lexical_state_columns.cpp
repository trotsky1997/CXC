#include "lexical_state_columns_detail.hpp"
#include <algorithm>
namespace cxc { namespace gpu_compile {
Outcome<LexicalStateColumns> lexical_state_columns_cpu(const std::string& source,std::size_t block_size){
    Outcome<LexicalStateColumns> result;result.used=Device::cpu;
    if(!block_size){result.error="lexical state block size must be positive";return result;}
    result.value.states.resize(source.size());
    auto mode=lexical_detail::normal;
    for(std::size_t block=0;block<source.size();){
        const auto end=block+std::min(block_size,source.size()-block);
        for(std::size_t i=block;i<end;++i){
            const auto step=lexical_detail::step(source.data(),source.size(),i,mode);
            result.value.states[i]=step.color;mode=step.next;
        }
        block=end;
    }
    lexical_detail::note_unsupported(source,result.value);return result;
}
#ifndef CXC_GPU_CUDA
Outcome<LexicalStateColumns> lexical_state_columns_gpu(const std::string&,std::size_t){
    Outcome<LexicalStateColumns> result;result.used=Device::gpu;result.error="CUDA lexical states unavailable";return result;
}
#endif
Outcome<LexicalStateColumns> lexical_state_columns(const std::string& source,Device requested,std::size_t chunk){
    if(requested==Device::cpu)return lexical_state_columns_cpu(source,chunk);
    auto result=lexical_state_columns_gpu(source,chunk);
    if(!result&&requested==Device::automatic)return lexical_state_columns_cpu(source,chunk);
    return result;
}
} }
