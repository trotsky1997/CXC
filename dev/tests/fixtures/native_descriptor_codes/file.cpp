// SPDX-License-Identifier: Apache-2.0
#include "support/file_bytes.h"
int main() {
    unsigned char bytes[4]={0,255,10,128};
    using namespace cxc::support::file_bytes;
    if(write("role.bin",bytes,4)!=Status::ok)return 1;
    std::vector<uint8_t> value;
    value.push_back(42);
    if(read("role.bin",value,3)!=Status::size_failed || value.size()!=1 || value[0]!=42)return 2;
    if(read("role.bin",value,4)!=Status::ok || value.size()!=4)return 3;
    for(unsigned i=0;i<4;++i)if(value[i]!=bytes[i])return 4;
    return 42;
}
