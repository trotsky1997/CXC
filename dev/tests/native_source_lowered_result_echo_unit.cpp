// SPDX-License-Identifier: Apache-2.0
#include "native/select/source_lowered_result_echo.hpp"
#include <array>
#include <cassert>
#include <iostream>
using namespace native;
using R=SourceLoweredResultEcho;using lowir::Type;using lowir::TypeKind;
namespace {
struct Fixture {
    target_model::Target target=target_model::Target::Linux;bool i386=false;
    Type ptr=Type::pointer(8);
    lowir::Signature sig{};std::array<lowir::Parameter,2> params{};CallLayout layout;
    Fixture(){
        sig.parameter_count=2;sig.result=Type::scalar(TypeKind::Void);
        params[0].type=ptr;params[0].pass=ir_model::PPM_INDIRECT_RESULT;
        params[0].alias=ir_model::PALM_EXCLUSIVE_RESULT;params[0].object_bytes=24;
        params[1].type=Type::scalar(TypeKind::I64);
        layout.args={{ArgClass::Gpr,0,1},{ArgClass::Gpr,1,1}};
        layout.parts={{RDI,0,0,8},{RSI,0,0,8}};
    }
    R run(){return source_lowered_result_echo(target,i386,ptr,sig,params.data(),layout);}
};
template<class M>void reject(M m){Fixture f;m(f);assert(f.run()==R::invalid);}
}
int main(){
    Fixture f;assert(f.run()==R::required);f.params[0].object_bytes=40;assert(f.run()==R::required);
    f.params[0].pass=ir_model::PPM_DIRECT;assert(f.run()==R::not_applicable);
    f=Fixture{};f.i386=true;assert(f.run()==R::not_applicable);
    f=Fixture{};f.ptr=Type::pointer(4);assert(f.run()==R::not_applicable);
    reject([](auto& f){f.sig.result=Type::scalar(TypeKind::I64);});
    reject([](auto& f){f.params[0].type=Type::pointer(4);});
    reject([](auto& f){f.params[0].alias=ir_model::PALM_DEFAULT;});
    reject([](auto& f){f.params[0].object_bytes=0;});
    reject([](auto& f){f.params[0].classes=1;});
    reject([](auto& f){f.params[0].shape.reserved=1;});
    reject([](auto& f){f.params[1].pass=ir_model::PPM_INDIRECT_RESULT;});
    reject([](auto& f){f.layout.sret=true;});
    reject([](auto& f){f.layout.result_parts=1;});
    reject([](auto& f){f.layout.args[0].cls=ArgClass::Memory;});
    reject([](auto& f){f.layout.args[0].part_count=2;});
    reject([](auto& f){f.layout.args[0].first_part=3;});
    reject([](auto& f){f.layout.parts[0].reg=RSI;});
    reject([](auto& f){f.layout.parts[0].stack=8;});
    reject([](auto& f){f.layout.parts[0].offset=8;});
    reject([](auto& f){f.layout.parts[0].size=4;});
    std::cout<<"source-lowered SysV result echo 2 extents + 3 unrelated +16 refusals\n";
}
