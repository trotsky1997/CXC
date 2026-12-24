// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <cwchar>
int main() {
    auto* file=std::tmpfile();if(!file)return 1;
    if(std::fwrite("abcd",1,4,file)!=4||std::fseek(file,0,SEEK_SET))return 2;
    if(std::fgetc(file)!='a')return 3;
    std::fpos_t saved{};if(std::fgetpos(file,&saved)||saved.offset!=1)return 4;
    if(std::fgetc(file)!='b'||std::fsetpos(file,&saved)||std::fgetc(file)!='b')return 5;
    if(std::ungetc('X',file)!='X'||std::ftell(file)!=1)return 6;
    if(std::fgetpos(file,&saved)||saved.offset!=1||std::fsetpos(file,&saved)||std::fgetc(file)!='b')return 7;
    saved.offset=77;auto before=saved;
    if(!std::fgetpos(nullptr,&saved)||saved.offset!=before.offset)return 8;
    return std::fclose(file)?9:0;
}
