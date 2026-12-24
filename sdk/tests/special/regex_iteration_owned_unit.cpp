// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include <vector>
#include "runtime_ieee_test.hpp"
static_assert(std::forward_iterator<std::cregex_iterator>);
int main(){
    const char text[]="a1 b22";const std::regex expression("([a-z])([0-9]+)");
    std::cregex_iterator first(text,text+6,expression),end;
    runtime_unit::expect(first!=end&&first->position()==0&&(*first)[2]=="1");
    auto independent=first;auto old=first++;
    runtime_unit::expect(old->position()==0&&independent->position()==0&&first->position()==3);
    runtime_unit::expect(first->prefix()==" "&&(*first)[2]=="22");
    ++independent;runtime_unit::expect(independent==first);++first;runtime_unit::expect(first==end);
    runtime_unit::expect(independent!=end&&independent->str()=="b22");
    {
        const char one[]="b";std::regex nullable("a*|b");std::vector<std::string> matches;std::vector<std::ptrdiff_t> positions;
        for(std::cregex_iterator current(one,one+1,nullable);current!=end;++current){matches.push_back(current->str());positions.push_back(current->position());}
        runtime_unit::expect(matches.size()==3&&matches[0].empty()&&matches[1]=="b"&&matches[2].empty());
        runtime_unit::expect(positions[0]==0&&positions[1]==0&&positions[2]==1);
    }
    {
        const char lines[]="a\nb";std::regex start("^.",std::regex_constants::ECMAScript|std::regex_constants::multiline);
        std::cregex_iterator current(lines,lines+3,start);
        runtime_unit::expect(current->str()=="a"&&current->position()==0);++current;
        runtime_unit::expect(current->str()=="b"&&current->position()==2);++current;runtime_unit::expect(current==end);
    }
    auto checked=cx::regex::try_begin(text,text+6,expression);runtime_unit::expect(bool(checked));
    auto advanced=cx::regex::try_advance(*checked);runtime_unit::expect(advanced&&*advanced&&(*checked)->position()==3);
    auto finished=cx::regex::try_advance(*checked);runtime_unit::expect(finished&&!*finished&&*checked==end);
    cx::regex::limits budget;budget.steps=1;
    auto bounded=cx::regex::try_compile(std::string_view("a+"),std::regex_constants::ECMAScript,budget);
    auto exhausted=cx::regex::try_begin(text,text+6,*bounded);
    runtime_unit::expect(!exhausted&&exhausted.error()==std::regex_constants::error_complexity);
    return runtime_unit::finish();
}
