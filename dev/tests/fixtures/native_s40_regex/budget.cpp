// SPDX-License-Identifier: Apache-2.0
#include <regex>

namespace rc=std::regex_constants;
int main() {
    std::regex saved("a");
    try {saved.assign("[z-a]");return 1;}
    catch(const std::regex_error& e){if(e.code()!=rc::error_range||!e.what()[0])return 2;}
    if(!std::regex_match("a",saved))return 3;
    auto invalid=cx::regex::try_compile(std::string_view("(a"),rc::ECMAScript);
    if(invalid||invalid.error()!=rc::error_paren)return 4;
    auto unsupported=cx::regex::try_compile(std::string_view("[x]"),rc::extended);
    if(unsupported||unsupported.error()!=rc::error_ctype)return 5;
    const char text[]="aaaa";
    std::cmatch m;
    cx::regex::limits limits;
    limits.instructions=2;
    auto tiny=cx::regex::try_compile(std::string_view("a"),rc::ECMAScript,limits);
    if(tiny||tiny.error()!=rc::error_space)return 6;
    limits={};limits.nesting=1;
    auto deep=cx::regex::try_compile(std::string_view("((x))"),rc::ECMAScript,limits);
    if(deep||deep.error()!=rc::error_stack)return 7;
    limits={};limits.steps=3;
    auto bounded=cx::regex::try_compile(std::string_view("a+"),rc::ECMAScript,limits);
    if(!bounded)return 8;
    auto result=cx::regex::try_match(text,text+4,m,*bounded);
    if(result||result.error()!=rc::error_complexity||!m.ready()||!m.empty())return 9;
    limits={};limits.backtrack_states=0;
    auto nochoice=cx::regex::try_compile(std::string_view("a|b"),rc::ECMAScript,limits);
    if(!nochoice)return 10;
    auto blocked=cx::regex::try_match(text,text+1,m,*nochoice);
    if(blocked||blocked.error()!=rc::error_space)return 11;
    return 42;
}
