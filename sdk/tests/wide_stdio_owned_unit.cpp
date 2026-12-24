// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <cwchar>
int main() {
    auto* file=std::tmpfile();if(!file)return 1;
    if(std::fwide(file,0)!=0||std::fwide(file,1)<=0)return 2;
    if(std::fputws(L"\u00e9\n",file)<0||std::fflush(file)||std::ftell(file)!=3)return 3;
    if(std::fseek(file,0,SEEK_SET))return 4;
    std::fpos_t start{};if(std::fgetpos(file,&start))return 5;
    if(std::fgetwc(file)!=L'\u00e9'||std::ungetwc(L'\u00e9',file)!=L'\u00e9'||std::fgetwc(file)!=L'\u00e9')return 6;
    wchar_t line[4]{};if(!std::fgetws(line,4,file)||line[0]!=L'\n'||line[1]!=0)return 7;
    if(std::fgetwc(file)!=WEOF||!std::feof(file)||std::ungetwc(L'X',file)!=L'X'||std::feof(file))return 8;
    if(std::fsetpos(file,&start)||std::fgetwc(file)!=L'\u00e9')return 9;
    if(std::fputc('x',file)!=EOF||!std::ferror(file)||std::fwide(file,0)<=0)return 10;
    return std::fclose(file)?11:0;
}
