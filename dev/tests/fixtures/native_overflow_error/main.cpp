// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
#include <cstring>
#include <utility>
#include <limits>
static_assert(noexcept(std::overflow_error(cx::rt::declval<const std::overflow_error&>())));
static_assert(noexcept(cx::rt::declval<std::overflow_error&>()=cx::rt::declval<const std::overflow_error&>()));
static_assert(noexcept(std::overflow_error(cx::rt::declval<std::overflow_error&&>())));
static_assert(noexcept(cx::rt::declval<std::overflow_error&>()=cx::rt::declval<std::overflow_error&&>()));
static bool equal(const std::exception& e,const char* s)noexcept{return std::strcmp(e.what(),s)==0;}
int main(){
    std::overflow_error saved("old");
    {
        char source[]={'b','o','u','n','d','\0'};
        std::overflow_error original(source);
        source[0]='X';
        if(!equal(original,"bound"))return 1;
        std::overflow_error copy(original);
        if(copy.what()!=original.what())return 2;
        std::overflow_error moved(std::move(copy));
        if(moved.what()!=original.what()||copy.what()!=original.what())return 3;
        saved=std::move(moved);
        if(saved.what()!=original.what()||moved.what()!=original.what())return 4;
        saved=saved;
        if(!equal(saved,"bound"))return 5;
    }
    if(!equal(saved,"bound"))return 6;
    std::string counted("overflow\0tail",13);
    std::overflow_error message(counted);
    counted[0]='X';
    if(!equal(message,"overflow")||message.what()[9]!='t'||message.what()[12]!='l'||message.what()[13]!='\0')return 7;
    int caught=0;
    try {throw_overflow(std::string("exact"));}
    catch(std::logic_error&){return 8;}
    catch(std::overflow_error&){++caught;}
    catch(...){return 9;}
    try {throw_overflow(std::string("named"));}
    catch(std::out_of_range&){return 10;}
    catch(const std::overflow_error& e){if(!equal(e,"named"))return 11;++caught;}
    catch(...){return 12;}
    try {throw_overflow(std::string("base runtime"));}
    catch(const std::runtime_error& e){if(!equal(e,"base runtime"))return 13;++caught;}
    catch(...){return 14;}
    try {throw_overflow(std::string("base exception"));}
    catch(const std::exception& e){if(!equal(e,"base exception"))return 15;++caught;}
    catch(...){return 16;}
    const auto max=(std::numeric_limits<std::size_t>::max)();
    if(checked_mapped_add(max,0)!=max||checked_mapped_add(max-1,1)!=max||checked_mapped_add(0,0)!=0)return 17;
    try {(void)checked_mapped_add(max,1);}
    catch(const std::overflow_error& e){
        if(!equal(e,"CXFMT mapped byte offset is not representable"))return 18;
        ++caught;
    }
    catch(...){return 19;}
    if(checked_mapped_add(max-2,2)!=max)return 20;
    return caught==5?42:21;
}
