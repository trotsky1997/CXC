#include "gpu_compile/float_minmax_codegen.hpp"
#include <cassert>
int main(){using namespace gpu_compile;
 auto a=encode_float_minmax({Target::X86_64,Abi::SysV,false,32});
 assert(a.status==Status::Ok&&a.size==5&&a.bytes[2]==0x5d);
 auto b=encode_float_minmax({Target::AArch64,Abi::AAPCS64,true,64});
 assert(b.status==Status::Ok&&b.size==12);
}
