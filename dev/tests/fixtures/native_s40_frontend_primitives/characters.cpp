// SPDX-License-Identifier: Apache-2.0
#include <cctype>
#include <cstring>
int main() {
    for(int c=-1;c<=255;++c) {
        bool alpha=(c>=65&&c<=90)||(c>=97&&c<=122);
        bool digit=c>=48&&c<=57;
        bool space=c==32||(c>=9&&c<=13);
        if(std::tolower(c)!=(c>=65&&c<=90?c+32:c)||std::toupper(c)!=(c>=97&&c<=122?c-32:c))return 10;
        if(static_cast<bool>(std::isalpha(c))!=alpha||static_cast<bool>(std::isdigit(c))!=digit||
           static_cast<bool>(std::isspace(c))!=space||static_cast<bool>(std::isalnum(c))!=(alpha||digit))return 1;
    }
    char text[]="aaaab_ext_vector_type";
    const char* view=text;
    const char* match=std::strstr(view,"ext_");
    if(match!=text+6||std::strstr(view,"")!=view||std::strstr(view,"aaaab")!=view)return 2;
    if(std::strstr(view,"aaaac")||std::strstr("","x")||std::strstr("abc","abcd"))return 3;
    char* suffix=std::strstr(text,"aab");
    if(suffix!=text+2)return 4;
    if(std::strchr(view,'a')!=text||std::strrchr(view,'a')!=text+3||std::strchr(view,'z')||
       std::strrchr(text,'z')||std::strpbrk(view,"")||std::strpbrk(view,"^~"))return 6;
    if(std::strchr(text,0)!=text+sizeof(text)-1||std::strrchr(view,0)!=text+sizeof(text)-1)return 7;
    char* marker=std::strpbrk(text,"bt");
    if(marker!=text+4)return 8;
    char bytes[]={static_cast<char>(0xff),'_',static_cast<char>(0xff),0};
    if(std::strchr(bytes,511)!=bytes||std::strrchr(bytes,-1)!=bytes+2||std::strpbrk(bytes,bytes+2)!=bytes)return 9;
    *suffix='\0';
    if(std::strstr(view,"ext_")||std::strstr(text,"aa")!=text)return 5;
    return 42;
}
