// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "regex_compile.hpp"

namespace cx::detail::regex {
template<class I,class C>struct input {
    I first,last;
    std::vector<C> text;
    std::vector<I> positions;
    bool previous_available=false;
    C previous{};
    input(I begin,I end):first(begin),last(end){}
    error_type read(const cx::regex::limits& limits,match_flag_type flags){
        if((flags&match_prev_avail)!=match_default){auto before=first;--before;previous=static_cast<C>(*before);previous_available=true;}
        for(auto current=first;current!=last;++current){
            if(text.size()==limits.input_units)return error_complexity;
            positions.push_back(current);text.push_back(static_cast<C>(*current));
        }
        positions.push_back(last);return no_error;
    }
};
struct match_out {bool found=false;error_type error=no_error;std::vector<long long> captures;};
template<class C>constexpr bool line_end(C value)noexcept{
    return value==C('\n')||value==C('\r')||(sizeof(C)>1&&(scalar(value)==0x2028||scalar(value)==0x2029));
}
template<class I,class C>
match_out execute(const input<I,C>& source,const program<C>& expression,size_t start,bool full,match_flag_type flags,size_t& steps){
    struct state {
        size_t pc=0,position=0;
        std::vector<long long> captures;
        std::vector<size_t> marks;
    };
    state current;current.position=start;current.captures.assign(2*(expression.groups+1),-1);
    current.marks.assign(expression.marks,size_t(-1));
    std::vector<state> choices;
    const bool insensitive=(expression.flags&icase)!=syntax_option_type(0);
    const bool lines=(expression.flags&multiline)!=syntax_option_type(0);
    auto equal=[&](C a,C b){return insensitive?fold(a)==fold(b):a==b;};
    for(;;){
        if(steps==expression.budget.steps)return {false,error_complexity,{}};++steps;
        if(current.pc>=expression.code.size())return {false,error_complexity,{}};
        const auto instruction=expression.code[current.pc];bool success=true;
        switch(instruction.op){
        case opcode::character:
            if(current.position==source.text.size()||!equal(source.text[current.position],instruction.value))success=false;
            else {++current.position;++current.pc;}break;
        case opcode::any:
            if(current.position==source.text.size()||line_end(source.text[current.position]))success=false;
            else {++current.position;++current.pc;}break;
        case opcode::character_class:
            if(current.position==source.text.size()||!expression.classes[instruction.first].matches(source.text[current.position],insensitive))success=false;
            else {++current.position;++current.pc;}break;
        case opcode::begin:{
            bool matches=false;
            if(current.position==0)matches=source.previous_available?(lines&&line_end(source.previous)):((flags&match_not_bol)==match_default);
            else matches=lines&&line_end(source.text[current.position-1]);
            if(matches)++current.pc;else success=false;break;
        }
        case opcode::end:{
            bool matches=current.position==source.text.size()?(flags&match_not_eol)==match_default:(lines&&line_end(source.text[current.position]));
            if(matches)++current.pc;else success=false;break;
        }
        case opcode::boundary:{
            bool before=current.position?(classify(source.text[current.position-1])&word)!=0:
                (source.previous_available&&(classify(source.previous)&word)!=0);
            bool after=current.position<source.text.size()&&(classify(source.text[current.position])&word)!=0;
            bool boundary=before!=after;
            if(current.position==0&&!source.previous_available&&(flags&match_not_bow)!=match_default)boundary=false;
            if(current.position==source.text.size()&&(flags&match_not_eow)!=match_default)boundary=false;
            if(boundary!=(instruction.first!=0))++current.pc;else success=false;break;
        }
        case opcode::backreference:{
            const auto first=current.captures[2*instruction.first],last=current.captures[2*instruction.first+1];
            if(first<0||last<first){++current.pc;break;}
            const auto length=static_cast<size_t>(last-first);
            if(length>source.text.size()-current.position){success=false;break;}
            for(size_t i=0;i<length;++i)if(!equal(source.text[static_cast<size_t>(first)+i],source.text[current.position+i])){success=false;break;}
            if(success){current.position+=length;++current.pc;}break;
        }
        case opcode::save:current.captures[instruction.first]=static_cast<long long>(current.position);++current.pc;break;
        case opcode::clear:
            for(size_t i=instruction.first;i<instruction.second;++i)current.captures[i]=-1;
            ++current.pc;break;
        case opcode::split:
            if(choices.size()==expression.budget.backtrack_states)return {false,error_space,{}};
            choices.push_back(current);choices.back().pc=instruction.second;current.pc=instruction.first;break;
        case opcode::jump:current.pc=instruction.first;break;
        case opcode::mark:current.marks[instruction.first]=current.position;++current.pc;break;
        case opcode::progress:
            if(current.marks[instruction.first]==current.position)success=false;else ++current.pc;break;
        case opcode::accept:
            if((full&&current.position!=source.text.size())||((flags&match_not_null)!=match_default&&current.position==start))success=false;
            else return {true,no_error,std::move(current.captures)};break;
        }
        if(!success){if(choices.empty())return {};current=std::move(choices.back());choices.pop_back();}
    }
}
template<class I,class C>
match_out find(const input<I,C>& source,const program<C>& expression,bool full,match_flag_type flags,size_t start=0){
    size_t steps=0;
    const bool continuous=full||(flags&match_continuous)!=match_default;
    for(size_t position=start;position<=source.text.size();++position){
        auto result=execute(source,expression,position,full,flags,steps);
        if(result.error!=no_error||result.found)return result;
        if(continuous)break;
    }
    return {};
}
}
