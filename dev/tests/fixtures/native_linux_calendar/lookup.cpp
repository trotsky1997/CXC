// SPDX-License-Identifier: Apache-2.0
#include "lookup.hpp"

int main(){
    using sv=std::string_view;
    const char bytes[]={' ',0,'x','\t',0};
    const sv view(bytes,5);
    if(!sv{}.empty() || sv{}.find_last_not_of(' ')!=sv::npos)return 11;
    if(view.find_last_not_of('x',0)!=0 || view.find_last_not_of('\0')!=3)return 12;
    if(view.find_last_not_of(sv{})!=4 || view.find_last_not_of("",1)!=1)return 13;
    if(view.find_last_not_of(" \t",100)!=4 || view.find_last_not_of(" \t",3)!=2)return 14;
    if(view.find_last_not_of(" \t\0",100,3)!=2 || view.find_last_not_of(view)!=sv::npos)return 15;
    using cx::lookup::Scope;
    std::vector<std::string> headers;
    if(cx::lookup::queries("int x;\n",headers)!=Scope::names || !headers.empty())return 16;
    if(cx::lookup::queries("__has_  ## include",headers)!=Scope::tree)return 17;
    if(cx::lookup::queries("#if __has_include(\"prefix/file.hpp\")\n#endif\n",headers)!=Scope::names ||
       headers.size()!=1 || headers.front()!="prefix/file.hpp")return 18;
    return 42;
}
