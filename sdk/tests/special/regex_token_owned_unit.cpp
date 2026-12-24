// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include <vector>
#include "runtime_ieee_test.hpp"
static_assert(std::forward_iterator<std::cregex_token_iterator>);
static std::vector<std::string> split(const char* first,const char* last,const std::regex& delimiter){
    std::vector<std::string> values;
    for(std::cregex_token_iterator current(first,last,delimiter,-1),end;current!=end;++current)values.push_back(current->str());
    return values;
}
int main(){
    const std::regex comma(",");
    const char text[]="a,b,c";auto values=split(text,text+5,comma);
    runtime_unit::expect(values.size()==3&&values[0]=="a"&&values[1]=="b"&&values[2]=="c");
    const char leading[]=",a,";auto edges=split(leading,leading+3,comma);
    runtime_unit::expect(edges.size()==2&&edges[0].empty()&&edges[1]=="a");
    const char unmatched[]="whole";auto whole=split(unmatched,unmatched+5,comma);
    runtime_unit::expect(whole.size()==1&&whole[0]=="whole");
    const char empty[]="";auto empty_part=split(empty,empty,comma);
    runtime_unit::expect(empty_part.size()==1&&empty_part[0].empty());
    {
        const char fields[]="x=12 y=3";std::regex pairs("([a-z])=([0-9]+)");
        const int selectors[]{2,1};std::vector<std::string> selected;
        for(std::cregex_token_iterator current(fields,fields+8,pairs,selectors),end;current!=end;++current)selected.push_back(current->str());
        runtime_unit::expect(selected.size()==4&&selected[0]=="12"&&selected[1]=="x"&&selected[2]=="3"&&selected[3]=="y");
        std::cregex_token_iterator current(fields,fields+8,pairs,{1,2}),end;
        auto copied=current;auto previous=current++;
        runtime_unit::expect(previous->str()=="x"&&copied->str()=="x"&&current->str()=="12");
        ++copied;runtime_unit::expect(copied==current);
    }
    {
        std::vector<std::string> mixed;
        for(std::cregex_token_iterator current(text,text+5,comma,{-1,0}),end;current!=end;++current)mixed.push_back(current->str());
        runtime_unit::expect(mixed.size()==5&&mixed[0]=="a"&&mixed[1]==","&&mixed[2]=="b"&&mixed[3]==","&&mixed[4]=="c");
        const char one[]="b";std::regex zero("a*");auto progress=split(one,one+1,zero);
        runtime_unit::expect(progress.size()==2&&progress[0].empty()&&progress[1]=="b");
    }
    auto checked=cx::regex::try_tokens(text,text+5,comma,-1);runtime_unit::expect(checked&&(*checked)->str()=="a");
    auto advanced=cx::regex::try_advance(*checked);runtime_unit::expect(advanced&&*advanced&&(*checked)->str()=="b");
    auto invalid=cx::regex::try_tokens(text,text+5,comma,-2);
    runtime_unit::expect(!invalid&&invalid.error()==std::regex_constants::error_backref);
    return runtime_unit::finish();
}
