// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
#include <cstring>
#include <utility>

static_assert(noexcept(std::out_of_range(cx::rt::declval<const std::out_of_range&>())));
static_assert(noexcept(cx::rt::declval<std::out_of_range&>()=cx::rt::declval<const std::out_of_range&>()));
static_assert(noexcept(std::out_of_range(cx::rt::declval<std::out_of_range&&>())));
static_assert(noexcept(cx::rt::declval<std::out_of_range&>()=cx::rt::declval<std::out_of_range&&>()));
static bool equal(const std::exception& e,const char* s)noexcept{return std::strcmp(e.what(),s)==0;}
int main(){
    std::out_of_range saved("old");
    {
        char source[]={'b','o','u','n','d','\0'};
        std::out_of_range original(source);
        source[0]='X';
        if(!equal(original,"bound"))return 1;
        std::out_of_range copy(original);
        if(copy.what()!=original.what())return 2;
        std::out_of_range moved(std::move(copy));
        if(moved.what()!=original.what()||copy.what()!=original.what())return 3;
        saved=std::move(moved);
        if(saved.what()!=original.what()||moved.what()!=original.what())return 4;
        saved=saved;
        if(!equal(saved,"bound"))return 5;
    }
    if(!equal(saved,"bound"))return 6;
    std::string counted("range\0tail",10);
    std::out_of_range message(counted);
    counted[0]='X';
    if(!equal(message,"range")||message.what()[6]!='t'||message.what()[9]!='l'||message.what()[10]!='\0')return 7;
    int caught=0;
    try {throw_range(std::string("unnamed reference"));}
    catch(std::invalid_argument&){return 8;}
    catch(std::out_of_range&){++caught;}
    catch(...){return 9;}
    try {throw_range(std::string("named reference"));}
    catch(std::out_of_range& e){if(!equal(e,"named reference"))return 10;++caught;}
    catch(...){return 11;}
    try {throw_range(std::string("base logic"));}
    catch(const std::logic_error& e){if(!equal(e,"base logic"))return 12;++caught;}
    catch(...){return 13;}
    try {throw_range(std::string("base exception"));}
    catch(const std::exception& e){if(!equal(e,"base exception"))return 14;++caught;}
    catch(...){return 15;}
    return caught==4?42:16;
}
