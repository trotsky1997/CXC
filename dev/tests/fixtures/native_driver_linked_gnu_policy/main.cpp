// SPDX-License-Identifier: Apache-2.0
#include "driver/driver_linked_gnu_policy.h"
#include <string>
#include <vector>

int main(){
    using driver::linked_gnu_available;
    using driver::require_linked_gnu;
    using driver::choose_engine_path;
    using driver::append_linked_gnu_sysroot;
    if(linked_gnu_available())return 1;
    const std::string self("/task-owned/cxc");
    if(choose_engine_path(self,"native")!=self||
       choose_engine_path(self,"gcc")!=self||
       choose_engine_path(self,"auto")!=self)return 2;
    std::string error;
    require_linked_gnu("native",error);
    if(!error.empty())return 3;
    require_linked_gnu("gcc",error);
    if(error!="this CXC build has no linked GNU driver")return 4;
    const std::string would_be_linked("/task-owned/sdk/usr/lib/cx/lib/cxc/bin/g++");
    const std::vector<std::string> rest={"-c","input.cpp"};
    std::vector<std::string> args={self,"-std=c++23"};
    const auto* original=args.data();
    const auto cap=args.capacity();
    append_linked_gnu_sysroot(false,would_be_linked,rest,args,error);
    if(error!="this CXC build has no linked GNU driver"||args.data()!=original||
       args.capacity()!=cap||args.size()!=2||args[0]!=self||args[1]!="-std=c++23")return 5;
    error.clear();
    append_linked_gnu_sysroot(true,self,rest,args,error);
    if(!error.empty()||args.data()!=original||args.size()!=2)return 6;
    append_linked_gnu_sysroot(false,would_be_linked,{"--sysroot","/explicit"},args,error);
    if(!error.empty()||args.data()!=original||args.size()!=2)return 7;
    return 42;
}
