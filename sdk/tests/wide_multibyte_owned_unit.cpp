// SPDX-License-Identifier: Apache-2.0
#include <cwchar>
#include <cuchar>
#include <cerrno>
int main() {
    std::mbstate_t state{};wchar_t value=0;char32_t scalar=0;char bytes[5]{};
    if(!std::mbsinit(&state)||std::mbrtowc(&value,"\xc3",1,&state)!=std::size_t(-2))return 1;
    if(std::mbrtoc32(&scalar,"\xa9",1,&state)!=1||scalar!=U'\u00e9'||!std::mbsinit(&state))return 2;
    if(std::wcrtomb(bytes,L'\u00e9',&state)!=2||static_cast<unsigned char>(bytes[0])!=0xc3)return 3;
    errno=0;if(std::mbrtowc(&value,"\xc0",1,&state)!=std::size_t(-1)||errno!=EILSEQ)return 4;
    const char* source="A\xc3\xa9";const char* original=source;wchar_t wide[4]{};
    if(std::mbsrtowcs(nullptr,&source,0,&state)!=2||source!=original)return 5;
    if(std::mbsrtowcs(wide,&source,1,&state)!=1||source!=original+1||wide[0]!=L'A')return 6;
    if(std::mbsrtowcs(wide+1,&source,3,&state)!=1||source!=nullptr||wide[1]!=L'\u00e9')return 7;
    const wchar_t* input=wide;
    if(std::wcsrtombs(bytes,&input,2,&state)!=1||input!=wide+1)return 8;
    if(std::wcsrtombs(bytes+1,&input,4,&state)!=2||input!=nullptr)return 9;
    if(std::btowc('A')!=L'A'||std::wctob(L'\u00e9')!=EOF)return 10;
    return 0;
}
