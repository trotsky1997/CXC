// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <cx/stdio_temporary.hpp>
int main() {
    auto* first=std::tmpfile();auto* second=std::tmpfile();if(!first||!second)return 1;
    if(std::fwrite("abc",1,3,first)!=3||std::ftell(first)!=3||std::ftell(second)!=0)return 2;
    std::rewind(first);char bytes[4]{};
    if(std::fread(bytes,1,4,first)!=3||!std::feof(first)||bytes[0]!='a'||bytes[2]!='c')return 3;
    if(std::fclose(first)||std::fclose(second))return 4;
    if(cx_stdio_adopt_native(~static_cast<__UINTPTR_TYPE__>(0),cx_stdio_native_read)!=nullptr)return 5;
    return 0;
}
