// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
int main() {
    auto* file=std::tmpfile();if(!file)return 1;
    if(std::fwrite("ab",1,2,file)!=2||std::fseek(file,0,SEEK_SET))return 2;
    if(std::fgetc(file)!='a'||std::ungetc(255,file)!=255||std::ungetc('x',file)!=EOF)return 3;
    if(std::fgetc(file)!=255||std::fgetc(file)!='b'||std::fgetc(file)!=EOF||!std::feof(file))return 4;
    if(std::ungetc('Q',file)!='Q'||std::feof(file)||std::fgetc(file)!='Q')return 5;
    if(std::fseek(file,0,SEEK_SET)||std::ungetc('Z',file)!='Z'||std::fseek(file,0,SEEK_SET)||std::fgetc(file)!='a')return 6;
    return std::fclose(file)?7:0;
}
