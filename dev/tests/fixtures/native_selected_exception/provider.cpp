// SPDX-License-Identifier: Apache-2.0
#include "vendor_error.hpp"
int unwound=0;
VendorError::VendorError(int identity,const char* message):id(identity),message_(message){}
const char* VendorError::what()const noexcept{return message_.what();}
struct Scope {
    int marker;
    ~Scope()noexcept{unwound=unwound*10+marker;}
};
[[noreturn]] void raise_new(int id,const char* message){
    Scope outer{1},inner{2};
    throw ParseError(id,message);
}
[[noreturn]] void raise_copy(const ParseError& error){
    Scope outer{3},inner{4};
    throw error;
}
