// SPDX-License-Identifier: Apache-2.0
// Exact bounded first-parameter predicate; synthetic input controls only.
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
using lowir::Type;
lowir::Parameter first(bool provider) {
    lowir::Parameter p{};p.type=Type::pointer(8);p.object_bytes=24;
    p.pass=provider?ir_model::PPM_INDIRECT_RESULT:ir_model::PPM_DIRECT;
    p.alias=provider?ir_model::PALM_EXCLUSIVE_RESULT:ir_model::PALM_DEFAULT;
    return p;
}
template<class M>void reject(bool provider,M m){auto p=first(provider);m(p);assert(check_native_program_caller_first_parameter(p,Type::pointer(8),provider));}
int main() {
    for(bool provider:{true,false}) {
        auto p=first(provider);assert(!check_native_program_caller_first_parameter(p,Type::pointer(8),provider));
        const auto actual=observe_native_program_caller_first_parameter(p);
        assert(actual.pointer_bytes==8&&actual.object_bytes==24&&actual.pass==(provider?1:0)&&
               actual.alias==(provider?2:0)&&!actual.classes&&actual.default_shape);
    }
    reject(true,[](auto& p){p.object_bytes=0;});reject(false,[](auto& p){p.object_bytes=0;});
    reject(true,[](auto& p){p.object_bytes=16;});reject(false,[](auto& p){p.object_bytes=16;});
    reject(true,[](auto& p){p.pass=ir_model::PPM_DIRECT;});
    reject(false,[](auto& p){p.pass=ir_model::PPM_INDIRECT_RESULT;});
    reject(true,[](auto& p){p.alias=ir_model::PALM_DEFAULT;});
    reject(false,[](auto& p){p.alias=ir_model::PALM_EXCLUSIVE_RESULT;});
    reject(false,[](auto& p){p.type=Type::pointer(4);});
    reject(false,[](auto& p){p.classes=1;});
    reject(false,[](auto& p){p.shape.reserved=1;});
    // Actual same helper used by selected result and second value
    // parameter guards; retain the failed first-parameter mutation above.
    lowir::Signature result{};
    assert(native_program_caller_default_shape(result.boundary.result_shape));
    result.boundary.result_shape.reserved=1;
    assert(!native_program_caller_default_shape(result.boundary.result_shape));
    lowir::Parameter value{};value.type=Type::scalar(lowir::TypeKind::I64);
    assert(native_program_caller_default_shape(value.shape));
    value.shape.reserved=1;
    assert(!native_program_caller_default_shape(value.shape));
    const auto malformed=first(false);
    auto reserved=malformed;reserved.shape.reserved=1;
    assert(!observe_native_program_caller_first_parameter(reserved).default_shape);
    std::cout<<"selected caller first parameter 2 roles + 13 mutations and actual reserved metadata\n";
}
