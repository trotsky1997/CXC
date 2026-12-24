// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include "runtime_ieee_test.hpp"
namespace rc=std::regex_constants;
int main(){
    cx::regex::limits limits;limits.pattern_units=2;
    auto long_pattern=cx::regex::try_compile(std::string_view("abc"),rc::ECMAScript,limits);
    runtime_unit::expect(!long_pattern&&long_pattern.error()==rc::error_space);
    limits={};limits.nesting=1;
    auto deep=cx::regex::try_compile(std::string_view("((x))"),rc::ECMAScript,limits);
    runtime_unit::expect(!deep&&deep.error()==rc::error_stack);
    limits={};limits.instructions=2;
    auto program=cx::regex::try_compile(std::string_view("a"),rc::ECMAScript,limits);
    runtime_unit::expect(!program&&program.error()==rc::error_space);
    limits={};limits.steps=3;
    auto bounded=cx::regex::try_compile(std::string_view("a+"),rc::ECMAScript,limits);runtime_unit::expect(bool(bounded));
    const char text[]="aaaa";std::cmatch result;
    auto exhausted=cx::regex::try_match(text,text+4,result,*bounded);
    runtime_unit::expect(!exhausted&&exhausted.error()==rc::error_complexity&&result.ready()&&result.empty());
    limits={};limits.input_units=2;
    auto small_input=cx::regex::try_compile(std::string_view("a"),rc::ECMAScript,limits);
    auto too_long=cx::regex::try_search(text,text+4,result,*small_input);
    runtime_unit::expect(!too_long&&too_long.error()==rc::error_complexity);
    limits={};limits.backtrack_states=0;
    auto no_states=cx::regex::try_compile(std::string_view("a|b"),rc::ECMAScript,limits);
    auto fork=cx::regex::try_match(text,text+1,result,*no_states);
    runtime_unit::expect(!fork&&fork.error()==rc::error_space);
    auto ordinary=cx::regex::try_compile(std::string_view("b"));
    auto absent=cx::regex::try_search(text,text+4,result,*ordinary);
    runtime_unit::expect(absent.has_value()&&!*absent);
    return runtime_unit::finish();
}
