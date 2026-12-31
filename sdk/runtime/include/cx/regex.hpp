// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/regex.hpp requires the freestanding SDK"
#endif
#ifndef _GLIBCXX_REGEX
#define _GLIBCXX_REGEX 1
#endif
#include "regex_execute.hpp"

namespace cx::detail::regex {
#if defined(CX_RT_NATIVE_REGEX)
// String iterators in the selected SDK are char pointers. No incomplete
// iterator concepts are exposed in std or used to accept other iterators.
template<class I> concept pattern_position=std::is_same_v<I,char*>||std::is_same_v<I,const char*>;
template<class I> concept match_position=pattern_position<I>;
template<class I> using code_unit_t=typename std::iterator_traits<I>::value_type;
template<class I> using difference_t=typename std::iterator_traits<I>::difference_type;
#else
template<class I> concept pattern_position=std::input_iterator<I>;
template<class I> concept match_position=std::bidirectional_iterator<I>;
template<class I> using code_unit_t=std::iter_value_t<I>;
template<class I> using difference_t=std::iter_difference_t<I>;
#endif
}

namespace std {
template<class C>class regex_traits {
public:
    using char_type=C;using string_type=basic_string<C>;using char_class_type=unsigned;
    static size_t length(const C* source){return char_traits<C>::length(source);}
    C translate(C value)const noexcept{return value;}
    C translate_nocase(C value)const noexcept{return cx::detail::regex::fold(value);}
    template<class I>string_type transform(I first,I last)const{return string_type(first,last);}
    template<class I>string_type transform_primary(I first,I last)const{string_type result;for(;first!=last;++first)result.push_back(translate_nocase(*first));return result;}
    template<class I>char_class_type lookup_classname(I first,I last,bool insensitive=false)const{
        string_type name(first,last);return cx::detail::regex::class_name(basic_string_view<C>(name.data(),name.size()),insensitive);
    }
    template<class I>string_type lookup_collatename(I first,I last)const{
        string_type value(first,last);if(value.size()==1)return value;
        if(value==string_type{C('t'),C('a'),C('b')})return string_type(1,C('\t'));
        if(value==string_type{C('s'),C('p'),C('a'),C('c'),C('e')})return string_type(1,C(' '));return {};
    }
    bool isctype(C value,char_class_type mask)const noexcept{return (cx::detail::regex::classify(value)&mask)!=0;}
    int value(C c,int base)const noexcept{
        auto unit=cx::detail::regex::fold(c);int result=unit>=C('0')&&unit<=C('9')?int(unit-C('0')):unit>=C('a')&&unit<=C('f')?int(unit-C('a'))+10:-1;
        return (base==8||base==10||base==16)&&result>=0&&result<base?result:-1;
    }
};

template<class C,class Traits=regex_traits<C>>class basic_regex {
#if defined(CX_RT_NATIVE_REGEX)
    static_assert(is_same_v<C,char>,"selected regex supports char code units");
#else
    static_assert(is_same_v<C,char>||is_same_v<C,wchar_t>,"native regex supports char and wchar_t code units");
#endif
    static_assert(is_same_v<Traits,regex_traits<C>>,"native regex uses its classic traits profile");
    shared_ptr<const cx::detail::regex::program<C>> program_;
public:
    using value_type=C;using traits_type=Traits;using string_type=basic_string<C>;using flag_type=regex_constants::syntax_option_type;
    static constexpr flag_type icase=regex_constants::icase,nosubs=regex_constants::nosubs,optimize=regex_constants::optimize,collate=regex_constants::collate;
    static constexpr flag_type ECMAScript=regex_constants::ECMAScript,basic=regex_constants::basic,extended=regex_constants::extended,awk=regex_constants::awk,grep=regex_constants::grep,egrep=regex_constants::egrep,multiline=regex_constants::multiline;
    basic_regex()noexcept=default;
    basic_regex(const basic_regex&)noexcept=default;
    basic_regex(basic_regex&&)noexcept=default;
    basic_regex& operator=(const basic_regex&)noexcept=default;
    basic_regex& operator=(basic_regex&&)noexcept=default;
    explicit basic_regex(const C* pattern,flag_type flags=ECMAScript){assign(pattern,flags);}
    basic_regex(const C* pattern,size_t size,flag_type flags=ECMAScript){assign(pattern,size,flags);}
    template<class T,class A>explicit basic_regex(const basic_string<C,T,A>& pattern,flag_type flags=ECMAScript){assign(pattern,flags);}
    template<cx::detail::regex::pattern_position I>basic_regex(I first,I last,flag_type flags=ECMAScript){assign(first,last,flags);}
    basic_regex(initializer_list<C> pattern,flag_type flags=ECMAScript){assign(pattern.begin(),pattern.end(),flags);}
    basic_regex& operator=(const C* pattern){return assign(pattern);}
    template<class T,class A>basic_regex& operator=(const basic_string<C,T,A>& pattern){return assign(pattern);}
    basic_regex& operator=(initializer_list<C> pattern){return assign(pattern.begin(),pattern.end());}
    basic_regex& assign(const basic_regex& other)noexcept{return *this=other;}
    basic_regex& assign(basic_regex&& other)noexcept{return *this=std::move(other);}
    basic_regex& assign(const C* pattern,flag_type flags=ECMAScript){return assign(pattern,Traits::length(pattern),flags);}
    basic_regex& assign(const C* pattern,size_t size,flag_type flags=ECMAScript){
        regex_constants::error_type error;if(!__try_assign(basic_string_view<C>(pattern,size),error,flags))cx::detail::regex::fail(error);return *this;
    }
    template<class T,class A>basic_regex& assign(const basic_string<C,T,A>& pattern,flag_type flags=ECMAScript){return assign(pattern.data(),pattern.size(),flags);}
    template<cx::detail::regex::pattern_position I>basic_regex& assign(I first,I last,flag_type flags=ECMAScript){string_type text(first,last);return assign(text,flags);}
    unsigned mark_count()const noexcept{return program_?static_cast<unsigned>(program_->groups):0;}
    flag_type flags()const noexcept{return program_?program_->flags:ECMAScript;}
    void swap(basic_regex& other)noexcept{program_.swap(other.program_);}
    bool __try_assign(basic_string_view<C> pattern,regex_constants::error_type& error,flag_type flags=ECMAScript,cx::regex::limits limits={}){
        auto compiled=cx::detail::regex::compile(pattern,flags,limits);
        if(!compiled){error=compiled.error();return false;}program_=std::move(*compiled);error=cx::detail::regex::no_error;return true;
    }
    const shared_ptr<const cx::detail::regex::program<C>>& __program()const noexcept{return program_;}
};
template<class C,class T>void swap(basic_regex<C,T>& a,basic_regex<C,T>& b)noexcept{a.swap(b);}
using regex=basic_regex<char>;
#if !defined(CX_RT_NATIVE_REGEX)
using wregex=basic_regex<wchar_t>;
#endif

template<class I>class sub_match:public pair<I,I> {
public:
    using value_type=cx::detail::regex::code_unit_t<I>;using difference_type=cx::detail::regex::difference_t<I>;using iterator=I;using string_type=basic_string<value_type>;
    bool matched=false;
    sub_match()=default;
    difference_type length()const{return matched?std::distance(this->first,this->second):difference_type(0);}
    string_type str()const{return matched?string_type(this->first,this->second):string_type();}
    operator string_type()const{return str();}
    int compare(const sub_match& other)const{return compare(other.str());}
    int compare(const string_type& other)const{auto value=str();auto size=std::min(value.size(),other.size());auto order=char_traits<value_type>::compare(value.data(),other.data(),size);return order?order:value.size()<other.size()?-1:value.size()>other.size()?1:0;}
    int compare(const value_type* other)const{return compare(string_type(other));}
    friend bool operator==(const sub_match& a,const sub_match& b){return a.compare(b)==0;}
    friend strong_ordering operator<=>(const sub_match& a,const sub_match& b){return a.compare(b)<=>0;}
    friend bool operator==(const sub_match& a,const string_type& b){return a.compare(b)==0;}
    friend bool operator==(const sub_match& a,const value_type* b){return a.compare(b)==0;}
};
template<class I,class Allocator=allocator<sub_match<I>>>class match_results {
    static_assert(is_same_v<Allocator,allocator<sub_match<I>>>,"native match_results uses std::allocator");
    vector<sub_match<I>> values_;
    sub_match<I> prefix_,suffix_,unmatched_;
    I base_{};
    bool ready_=false;
public:
    using value_type=sub_match<I>;using const_reference=const value_type&;using reference=const_reference;
    using const_iterator=typename vector<value_type>::const_iterator;using iterator=const_iterator;
    using difference_type=cx::detail::regex::difference_t<I>;using size_type=size_t;using allocator_type=Allocator;
    using char_type=cx::detail::regex::code_unit_t<I>;using string_type=basic_string<char_type>;
    explicit match_results(const Allocator& = {}){}
    bool ready()const noexcept{return ready_;}
    bool empty()const noexcept{return values_.empty();}
    size_type size()const noexcept{return values_.size();}
    size_type max_size()const noexcept{return values_.max_size();}
    allocator_type get_allocator()const noexcept{return {};}
    const_reference operator[](size_type index)const noexcept{return index<values_.size()?values_[index]:unmatched_;}
    const_reference prefix()const noexcept{return prefix_;}
    const_reference suffix()const noexcept{return suffix_;}
    difference_type length(size_type index=0)const{return (*this)[index].length();}
    difference_type position(size_type index=0)const{return (*this)[index].matched?std::distance(base_,(*this)[index].first):difference_type(-1);}
    string_type str(size_type index=0)const{return (*this)[index].str();}
    template<class Out>Out format(Out out,const char_type* first,const char_type* last,regex_constants::match_flag_type flags=regex_constants::format_default)const{
        if(unsigned(flags)&~2047u)cx::detail::regex::fail(regex_constants::error_ctype);
        if(!ready_||empty())return out;
        auto write=[&](const value_type& value){if(value.matched)for(auto cursor=value.first;cursor!=value.second;++cursor)*out++=*cursor;};
        const bool sed=(flags&regex_constants::format_sed)!=regex_constants::format_default;
        for(auto cursor=first;cursor!=last;++cursor){
            const auto c=*cursor;
            if(sed){
                if(c==char_type('&'))write((*this)[0]);
                else if(c==char_type('\\')&&cursor+1!=last){const auto next=*++cursor;if(next>=char_type('1')&&next<=char_type('9'))write((*this)[size_type(next-char_type('0'))]);else *out++=next;}
                else *out++=c;
            }else if(c==char_type('$')&&cursor+1!=last){
                const auto next=cursor[1];
                if(next==char_type('$')){*out++=char_type('$');++cursor;}
                else if(next==char_type('&')){write((*this)[0]);++cursor;}
                else if(next==char_type('`')){write(prefix_);++cursor;}
                else if(next==char_type('\'')){write(suffix_);++cursor;}
                else if(next>=char_type('0')&&next<=char_type('9')){
                    size_type index=size_type(next-char_type('0'));++cursor;
                    if(cursor+1!=last&&cursor[1]>=char_type('0')&&cursor[1]<=char_type('9'))index=index*10+size_type(*++cursor-char_type('0'));
                    write((*this)[index]);
                }else *out++=c;
            }else *out++=c;
        }
        return out;
    }
    template<class Out,class T,class A>Out format(Out out,const basic_string<char_type,T,A>& pattern,regex_constants::match_flag_type flags=regex_constants::format_default)const{return format(std::move(out),pattern.data(),pattern.data()+pattern.size(),flags);}
    template<class T,class A>string_type format(const basic_string<char_type,T,A>& pattern,regex_constants::match_flag_type flags=regex_constants::format_default)const{string_type result;format(std::back_inserter(result),pattern,flags);return result;}
    string_type format(const char_type* pattern,regex_constants::match_flag_type flags=regex_constants::format_default)const{string_type result;format(std::back_inserter(result),pattern,pattern+char_traits<char_type>::length(pattern),flags);return result;}
    const_iterator begin()const noexcept{return values_.begin();}
    const_iterator end()const noexcept{return values_.end();}
    const_iterator cbegin()const noexcept{return begin();}
    const_iterator cend()const noexcept{return end();}
    void swap(match_results& other)noexcept{
        values_.swap(other.values_);std::swap(prefix_,other.prefix_);std::swap(suffix_,other.suffix_);std::swap(unmatched_,other.unmatched_);std::swap(base_,other.base_);std::swap(ready_,other.ready_);
    }
    void __reset(I first,I last){values_.clear();base_=first;ready_=true;unmatched_.first=unmatched_.second=last;unmatched_.matched=false;prefix_=suffix_=unmatched_;}
    void __prefix(I first){prefix_.first=first;prefix_.matched=prefix_.first!=prefix_.second;}
    template<class C>void __success(const cx::detail::regex::input<I,C>& input,const vector<long long>& captures,size_t groups){
        values_.resize(groups+1);
        for(size_t i=0;i<=groups;++i){
            auto& value=values_[i];const auto first=captures[2*i],last=captures[2*i+1];
            if(first<0||last<first)value=unmatched_;
            else {value.first=input.positions[static_cast<size_t>(first)];value.second=input.positions[static_cast<size_t>(last)];value.matched=true;}
        }
        prefix_.first=input.first;prefix_.second=values_[0].first;prefix_.matched=captures[0]!=0;
        suffix_.first=values_[0].second;suffix_.second=input.last;suffix_.matched=static_cast<size_t>(captures[1])!=input.text.size();
    }
};
template<class I,class A>void swap(match_results<I,A>& a,match_results<I,A>& b)noexcept{a.swap(b);}
using csub_match=sub_match<const char*>;
using ssub_match=sub_match<string::const_iterator>;
using cmatch=match_results<const char*>;
using smatch=match_results<string::const_iterator>;
#if !defined(CX_RT_NATIVE_REGEX)
using wcsub_match=sub_match<const wchar_t*>;
using wssub_match=sub_match<wstring::const_iterator>;
using wcmatch=match_results<const wchar_t*>;
using wsmatch=match_results<wstring::const_iterator>;
#endif
}

namespace cx::detail::regex {
template<cx::detail::regex::match_position I,class A,class C,class T>
std::expected<bool,error_type> match(I first,I last,std::match_results<I,A>& results,const std::basic_regex<C,T>& expression,bool full,match_flag_type flags){
    results.__reset(first,last);if(!expression.__program())return false;
    if(unsigned(flags)&~255u)return std::unexpected(error_ctype);
    input<I,C> source(first,last);const auto& compiled=*expression.__program();
    if(auto error=source.read(compiled.budget,flags);error!=no_error)return std::unexpected(error);
    auto result=find(source,compiled,full,flags);if(result.error!=no_error)return std::unexpected(result.error);
    if(result.found)results.__success(source,result.captures,compiled.groups);
    return result.found;
}
}
namespace std {
template<cx::detail::regex::match_position I,class A,class C,class T>
bool regex_match(I first,I last,match_results<I,A>& result,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){
    auto matched=cx::detail::regex::match(first,last,result,expression,true,flags);if(!matched)cx::detail::regex::fail(matched.error());return *matched;
}
template<cx::detail::regex::match_position I,class C,class T>
bool regex_match(I first,I last,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){match_results<I> result;return regex_match(first,last,result,expression,flags);}
template<class C,class A,class T>
bool regex_match(const C* text,match_results<const C*,A>& result,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_match(text,text+char_traits<C>::length(text),result,expression,flags);}
template<class C,class T>
bool regex_match(const C* text,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_match(text,text+char_traits<C>::length(text),expression,flags);}
template<class C,class ST,class SA,class A,class T>
bool regex_match(const basic_string<C,ST,SA>& text,match_results<typename basic_string<C,ST,SA>::const_iterator,A>& result,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_match(text.begin(),text.end(),result,expression,flags);}
template<class C,class ST,class SA,class T>
bool regex_match(const basic_string<C,ST,SA>& text,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_match(text.begin(),text.end(),expression,flags);}
template<class C,class ST,class SA,class A,class T>
bool regex_match(basic_string<C,ST,SA>&&,match_results<typename basic_string<C,ST,SA>::const_iterator,A>&,const basic_regex<C,T>&,regex_constants::match_flag_type=regex_constants::match_default)=delete;
template<cx::detail::regex::match_position I,class A,class C,class T>
bool regex_search(I first,I last,match_results<I,A>& result,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){
    auto matched=cx::detail::regex::match(first,last,result,expression,false,flags);if(!matched)cx::detail::regex::fail(matched.error());return *matched;
}
template<cx::detail::regex::match_position I,class C,class T>
bool regex_search(I first,I last,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){match_results<I> result;return regex_search(first,last,result,expression,flags);}
template<class C,class A,class T>
bool regex_search(const C* text,match_results<const C*,A>& result,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_search(text,text+char_traits<C>::length(text),result,expression,flags);}
template<class C,class T>
bool regex_search(const C* text,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_search(text,text+char_traits<C>::length(text),expression,flags);}
template<class C,class ST,class SA,class A,class T>
bool regex_search(const basic_string<C,ST,SA>& text,match_results<typename basic_string<C,ST,SA>::const_iterator,A>& result,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_search(text.begin(),text.end(),result,expression,flags);}
template<class C,class ST,class SA,class T>
bool regex_search(const basic_string<C,ST,SA>& text,const basic_regex<C,T>& expression,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_search(text.begin(),text.end(),expression,flags);}
template<class C,class ST,class SA,class A,class T>
bool regex_search(basic_string<C,ST,SA>&&,match_results<typename basic_string<C,ST,SA>::const_iterator,A>&,const basic_regex<C,T>&,regex_constants::match_flag_type=regex_constants::match_default)=delete;
}
namespace cx::regex {
template<class C>
std::expected<std::basic_regex<C>,std::regex_constants::error_type> try_compile(std::basic_string_view<C> pattern,std::regex_constants::syntax_option_type flags=std::regex_constants::ECMAScript,limits budget={}){
    std::basic_regex<C> result;std::regex_constants::error_type error;
    if(!result.__try_assign(pattern,error,flags,budget))return std::unexpected(error);return result;
}
template<cx::detail::regex::match_position I,class A,class C,class T>
auto try_match(I first,I last,std::match_results<I,A>& result,const std::basic_regex<C,T>& expression,std::regex_constants::match_flag_type flags=std::regex_constants::match_default){return cx::detail::regex::match(first,last,result,expression,true,flags);}
template<cx::detail::regex::match_position I,class A,class C,class T>
auto try_search(I first,I last,std::match_results<I,A>& result,const std::basic_regex<C,T>& expression,std::regex_constants::match_flag_type flags=std::regex_constants::match_default){return cx::detail::regex::match(first,last,result,expression,false,flags);}
}
#include "regex_iteration.hpp"
