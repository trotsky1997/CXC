// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include "../../../src/driver/driver_sysroot_arguments.h"

struct Work { unsigned predicate=0,dereference=0,increment=0,compare=0; };
struct Input {
    const int* current;
    Work* work;
    int operator*() const { ++work->dereference; return *current; }
    Input& operator++(){++work->increment;++current;return *this;}
    bool operator!=(const Input& other) const {++work->compare;return current!=other.current;}
};
struct Find {
    int value;
    Work* work;
    bool operator()(int x){++work->predicate;return x==value;}
};
bool checked(const int* values,unsigned length,int value,bool expected,unsigned calls,unsigned increments,unsigned comparisons){
    Work w;
    const bool actual=std::any_of(Input{values,&w},Input{values+length,&w},Find{value,&w});
    return actual==expected&&w.predicate==calls&&w.dereference==calls&&
        w.increment==increments&&w.compare==comparisons;
}

int main(){
    const int values[]={2,3,5,7,11};
    if(!checked(values,0,2,false,0,0,1))return 1;
    if(!checked(values,5,2,true,1,0,1))return 2;
    if(!checked(values,5,5,true,3,2,3))return 3;
    if(!checked(values,5,11,true,5,4,5))return 4;
    if(!checked(values,5,13,false,5,5,6))return 5;
    unsigned calls=0;
    if(!std::any_of(values,values+5,[&](int v){++calls;return v>4;})||calls!=3)return 6;
    using driver::has_foreign_sysroot;
    const std::vector<std::string> flags={"-c","file.cpp","--sysrootx","--not-sysroot"};
    const auto* before=flags.data();
    if(has_foreign_sysroot(flags)||flags.data()!=before||flags.size()!=4||
       flags[0]!="-c"||flags[3]!="--not-sysroot")return 7;
    if(has_foreign_sysroot({})||
       !has_foreign_sysroot({"--sysroot","/one","file.cpp"})||
       !has_foreign_sysroot({"file.cpp","--sysroot=/two"})||
       !has_foreign_sysroot({"-isysroot","/three"})||
       !has_foreign_sysroot({"file.cpp","-isysroot/four"}))return 8;
    return 42;
}
