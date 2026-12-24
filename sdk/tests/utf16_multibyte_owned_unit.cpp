// SPDX-License-Identifier: Apache-2.0
#include <cuchar>
#include <cwchar>
#include <cerrno>
int main() {
    std::mbstate_t state{};char16_t unit=0;char bytes[5]{};
    if(std::mbrtoc16(&unit,"\xf0\x9f",2,&state)!=std::size_t(-2)||std::mbsinit(&state))return 1;
    if(std::mbrtoc16(&unit,"\x98\x80",2,&state)!=2||unit!=0xd83d)return 2;
    if(std::mbrtoc16(&unit,"x",1,&state)!=std::size_t(-3)||unit!=0xde00||!std::mbsinit(&state))return 3;
    if(std::mbrtoc16(&unit,"x",1,&state)!=1||unit!=u'x')return 4;
    if(std::c16rtomb(bytes,0xd83d,&state)!=0||std::mbsinit(&state))return 5;
    if(std::c16rtomb(bytes,0xde00,&state)!=4||!std::mbsinit(&state)||static_cast<unsigned char>(bytes[0])!=0xf0)return 6;
    errno=0;if(std::c16rtomb(bytes,0xdc00,&state)!=std::size_t(-1)||errno!=EILSEQ)return 7;
    char32_t scalar=0;
    if(std::mbrtoc32(&scalar,"\xf0\x9f\x98\x80",4,&state)!=4||scalar!=0x1f600)return 8;
    if(std::c32rtomb(bytes,scalar,&state)!=4)return 9;
    return 0;
}
