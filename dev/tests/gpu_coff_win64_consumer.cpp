// SPDX-License-Identifier: Apache-2.0
#include <cassert>
#include <cstdint>
#include <iostream>
extern "C" int cx_coff_choose(int,int,int,int);
extern "C" std::uint64_t cx_coff_choose_u64(std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t);
extern "C" std::uint32_t cx_coff_integer_block(std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t);
int main() {
    assert(cx_coff_choose(-3,2,101,202)==101);
    assert(cx_coff_choose(4,3,101,202)==202);
    assert(cx_coff_choose(3,3,101,202)==202);
    assert(cx_coff_choose(INT32_MIN,INT32_MAX,-9,9)==-9);
    assert(cx_coff_choose_u64(UINT64_MAX,2,4,7)==4);
    assert(cx_coff_choose_u64(1,2,4,7)==7);
    assert(cx_coff_choose_u64(2,2,99,42)==99);
    assert(cx_coff_integer_block(2,3,4,7)==19);
    assert(cx_coff_integer_block(0,0,0,123)==123);
    assert(cx_coff_integer_block(UINT32_MAX,2,3,5)==6);
    assert(cx_coff_integer_block(11,7,9,0xa5u)==7u);
    std::cout<<"CXC emitted AMD64 COFF functions linked and executed with a C++ caller.\n";
}
