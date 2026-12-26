// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <cx/base64_bytes_core.hpp>
#include "../../../src/support/driver_base64_string.h"

using cxc::support::base64;
using std::string;

int main(){
    if(base64(string())!=""||base64(string("f"))!="Zg=="||
       base64(string("fo"))!="Zm8="||base64(string("foo"))!="Zm9v")return 1;
    const char bytes[]={'f','o','o','\0',static_cast<char>(255),static_cast<char>(128)};
    const string input(bytes,sizeof(bytes));
    if(base64(input)!="Zm9vAP+A"||input.size()!=6||input[3]!='\0')return 2;
    if(base64(string(bytes,4))!="Zm9vAA=="||
       base64(string(bytes,5))!="Zm9vAP8=")return 3;
    // Both actual consumers in the same TU, using its one exact header.
    cx::rt::owned_char_storage owned(16);
    if(!cx::rt::try_encode_base64(owned,input.data(),input.size())||
       owned.size()!=8||string(owned.data(),owned.size())!=base64(input)||
       owned.c_str()[8]!='\0')return 4;
    std::size_t count=9;
    if(cx::rt::base64_encoded_size(static_cast<std::size_t>(-1),count)||count!=9)return 5;
    return 42;
}
