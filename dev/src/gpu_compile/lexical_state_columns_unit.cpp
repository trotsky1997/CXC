#include "lexical_state_columns.hpp"
#include <cassert>
using namespace cxc::gpu_compile;
int main(){
    const std::string source="x/* multi */y//line\\\r\ncontinued\n\"a\\\"b\"#line\n";
    auto one=lexical_state_columns_cpu(source,1),wide=lexical_state_columns_cpu(source,16);
    assert(one&&wide&&one.value.states==wide.value.states);
    auto state=one.value.states;
    assert(state[1]==LexicalState::block_comment&&state[2]==LexicalState::block_comment);
    assert(state[source.find("continued")]==LexicalState::line_comment);
    if(gpu_backend_built()){
        auto device=lexical_state_columns_gpu(source,3);
        if(device)assert(device.value.states==state);
    }
}
