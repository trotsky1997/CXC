// SPDX-License-Identifier: Apache-2.0
#include <string>
#include "../../../cxc_interpret_input_language.h"

using std::string;
using cxc::interpretation::input_plan_language;

int main(){
    const string path("a/b\\c.d");
    if(path.find_last_of("/\\")!=3||path.find_last_of('.')!=5)return 1;
    if(path.find_last_of("/\\",1)!=1||path.find_last_of("/\\",0)!=string::npos||
       path.find_last_of("/\\",999)!=3)return 2;
    if(path.find_last_of("z")!=string::npos||
       path.find_last_of("",string::npos)!=string::npos||
       string().find_last_of('/')!=string::npos)return 3;
    const char raw[]={'a','\0','x',static_cast<char>(0xff),'\\','\0',static_cast<char>(0x80)};
    const char set[]={'\0',static_cast<char>(0x80),static_cast<char>(0xff)};
    const string text(raw,sizeof(raw)),owned_set(set,sizeof(set));
    if(text.find_last_of(set,string::npos,sizeof(set))!=6||text.find_last_of(set)!=string::npos||
       text.find_last_of(owned_set)!=6)return 4;
    if(text.find_last_of(set,4,sizeof(set))!=3||text.find_last_of(set,2,sizeof(set))!=1||
       text.find_last_of('\0')!=5)return 5;
    if(text.find_last_not_of(set,string::npos,sizeof(set))!=4||
       text.find_last_not_of(owned_set,3)!=2||text.find_last_not_of(owned_set)!=4)return 6;
    if(text.find_last_of(static_cast<const char*>(nullptr),string::npos,0)!=string::npos||
       text.find_last_not_of(static_cast<const char*>(nullptr),string::npos,0)!=6||
       string().find_last_not_of("")!=string::npos)return 7;
    // Actual archive.cpp padding trim and module_conditions.cpp text trim.
    if(string("abc  ").find_last_not_of(' ')!=2||
       string("   ").find_last_not_of(' ')!=string::npos||
       string(" \t\rabc \t\r").find_last_not_of(" \t\r")!=5)return 8;
    const char name_raw[]={'n','a','m','e','\0','\0'};
    if(string(name_raw,6).find_last_not_of('\0')!=3)return 9;
    const string::size_type old_size=text.size(),old_capacity=text.capacity();
    const char* old_data=text.data();
    for(unsigned i=0;i<16;++i)(void)text.find_last_of(owned_set,i);
    if(text.size()!=old_size||text.capacity()!=old_capacity||text.data()!=old_data)return 10;
    // Exhaust all 256 byte values and inclusive position boundaries.
    string all;
    all.reserve(256);
    for(unsigned i=0;i<256;++i)all.push_back(static_cast<char>(i));
    for(unsigned i=0;i<256;++i){
        const char c=static_cast<char>(i);
        if(all.find_last_of(c)!=i)return 11;
        if(all.find_last_not_of(c,i)!=(i?i-1:string::npos))return 12;
        if(i&&all.find_last_of(c,i-1)!=string::npos)return 13;
        if(i<255&&all.find_last_not_of(c,i+1)!=i+1)return 14;
    }
    if(all.find_last_of(all)!=255||all.find_last_not_of(all)!=string::npos)return 15;
    // Exact unchanged production language detector, not an emulated path.
    if(input_plan_language("dir.with.dot/file.CPP")!="c++"||
       input_plan_language("C:\\dir.with.dot\\file.c")!="c"||
       !input_plan_language("dir.cpp/leaf").empty()||
       !input_plan_language("C:\\dir.cpp\\leaf").empty())return 16;
    if(input_plan_language("plain.ixx")!="c++"||
       input_plan_language("plain.c")!="c"||
       !input_plan_language("plain").empty()||
       !input_plan_language("a.txt").empty())return 17;
    return 42;
}
