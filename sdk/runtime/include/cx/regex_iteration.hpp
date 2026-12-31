// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "regex.hpp"

namespace std {
template<cx::detail::regex::match_position I,class C=cx::detail::regex::code_unit_t<I>,class Traits=regex_traits<C>>class regex_iterator {
    shared_ptr<const cx::detail::regex::input<I,C>> input_;
    shared_ptr<const cx::detail::regex::program<C>> program_;
    const basic_regex<C,Traits>* expression_=nullptr;
    match_results<I> match_;
    regex_constants::match_flag_type flags_=regex_constants::match_default;
    size_t first_=0,last_=0;
    bool ended_=true;
    void finish()noexcept{ended_=true;input_.reset();program_.reset();}
    void load(const cx::detail::regex::match_out& match,I prefix){
        match_.__reset(input_->first,input_->last);match_.__success(*input_,match.captures,program_->groups);match_.__prefix(prefix);
        first_=static_cast<size_t>(match.captures[0]);last_=static_cast<size_t>(match.captures[1]);ended_=false;
    }
public:
    using regex_type=basic_regex<C,Traits>;using value_type=match_results<I>;using difference_type=ptrdiff_t;
    using pointer=const value_type*;using reference=const value_type&;
    using iterator_category=forward_iterator_tag;using iterator_concept=forward_iterator_tag;
    regex_iterator()noexcept=default;
    regex_iterator(I first,I last,const regex_type& expression,regex_constants::match_flag_type flags=regex_constants::match_default){
        auto result=__try_initialize(first,last,expression,flags);if(!result)cx::detail::regex::fail(result.error());
    }
    regex_iterator(I,I,const regex_type&&,regex_constants::match_flag_type=regex_constants::match_default)=delete;
    reference operator*()const noexcept{return match_;}
    pointer operator->()const noexcept{return &match_;}
    regex_iterator& operator++(){auto result=__try_increment();if(!result)cx::detail::regex::fail(result.error());return *this;}
    regex_iterator operator++(int){auto previous=*this;++*this;return previous;}
    expected<bool,regex_constants::error_type> __try_initialize(I first,I last,const regex_type& expression,regex_constants::match_flag_type flags){
        finish();expression_=&expression;flags_=flags;match_.__reset(first,last);
        if(unsigned(flags)&~255u)return unexpected(regex_constants::error_ctype);
        if(!expression.__program())return false;
        auto prepared=make_shared<cx::detail::regex::input<I,C>>(first,last);
        program_=expression.__program();
        if(auto error=prepared->read(program_->budget,flags);error!=cx::detail::regex::no_error){finish();return unexpected(error);}
        input_=std::move(prepared);
        auto match=cx::detail::regex::find(*input_,*program_,false,flags);
        if(match.error!=cx::detail::regex::no_error){finish();return unexpected(match.error);}
        if(!match.found){finish();return false;}
        load(match,first);return true;
    }
    expected<bool,regex_constants::error_type> __try_increment(){
        if(ended_)return false;
        const auto prefix=input_->positions[last_];auto next=last_;
        if(first_==last_){
            if(last_==input_->text.size()){finish();return false;}
            auto nonempty=cx::detail::regex::find(*input_,*program_,false,
                flags_|regex_constants::match_continuous|regex_constants::match_not_null,last_);
            if(nonempty.error!=cx::detail::regex::no_error){finish();return unexpected(nonempty.error);}
            if(nonempty.found){load(nonempty,prefix);return true;}
            ++next;
        }
        auto match=cx::detail::regex::find(*input_,*program_,false,flags_,next);
        if(match.error!=cx::detail::regex::no_error){finish();return unexpected(match.error);}
        if(!match.found){finish();return false;}
        load(match,prefix);return true;
    }
    friend bool operator==(const regex_iterator& a,const regex_iterator& b){
        if(a.ended_||b.ended_)return a.ended_&&b.ended_;
        return a.expression_==b.expression_&&a.flags_==b.flags_&&a.input_->first==b.input_->first&&a.input_->last==b.input_->last&&a.first_==b.first_&&a.last_==b.last_;
    }
};
using cregex_iterator=regex_iterator<const char*>;
using sregex_iterator=regex_iterator<string::const_iterator>;
#if !defined(CX_RT_NATIVE_REGEX)
using wcregex_iterator=regex_iterator<const wchar_t*>;
using wsregex_iterator=regex_iterator<wstring::const_iterator>;
#endif

template<class Out,cx::detail::regex::match_position I,class C,class Traits>
Out regex_replace(Out out,I first,I last,const basic_regex<C,Traits>& expression,const C* format_first,const C* format_last,regex_constants::match_flag_type flags){
    if(unsigned(flags)&~2047u)cx::detail::regex::fail(regex_constants::error_ctype);
    const auto match_flags=static_cast<regex_constants::match_flag_type>(unsigned(flags)&255u);
    const bool copy=(flags&regex_constants::format_no_copy)==regex_constants::format_default;
    I written=first;
    for(regex_iterator<I,C,Traits> current(first,last,expression,match_flags),end;current!=end;++current){
        const auto& match=*current;
        if(copy)for(auto cursor=written;cursor!=match[0].first;++cursor)*out++=*cursor;
        out=match.format(std::move(out),format_first,format_last,flags);written=match[0].second;
        if((flags&regex_constants::format_first_only)!=regex_constants::format_default)break;
    }
    if(copy)for(auto cursor=written;cursor!=last;++cursor)*out++=*cursor;
    return out;
}
template<class Out,cx::detail::regex::match_position I,class C,class Traits>
Out regex_replace(Out out,I first,I last,const basic_regex<C,Traits>& expression,const C* format,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_replace(std::move(out),first,last,expression,format,format+char_traits<C>::length(format),flags);}
template<class Out,cx::detail::regex::match_position I,class C,class Traits,class ST,class SA>
Out regex_replace(Out out,I first,I last,const basic_regex<C,Traits>& expression,const basic_string<C,ST,SA>& format,regex_constants::match_flag_type flags=regex_constants::match_default){return regex_replace(std::move(out),first,last,expression,format.data(),format.data()+format.size(),flags);}
template<class C,class ST,class SA,class Traits,class FT,class FA>
basic_string<C,ST,SA> regex_replace(const basic_string<C,ST,SA>& input,const basic_regex<C,Traits>& expression,const basic_string<C,FT,FA>& format,regex_constants::match_flag_type flags=regex_constants::match_default){basic_string<C,ST,SA> out;regex_replace(std::back_inserter(out),input.begin(),input.end(),expression,format,flags);return out;}
template<class C,class ST,class SA,class Traits>
basic_string<C,ST,SA> regex_replace(const basic_string<C,ST,SA>& input,const basic_regex<C,Traits>& expression,const C* format,regex_constants::match_flag_type flags=regex_constants::match_default){basic_string<C,ST,SA> out;regex_replace(std::back_inserter(out),input.begin(),input.end(),expression,format,flags);return out;}
template<class C,class Traits,class FT,class FA>
basic_string<C> regex_replace(const C* input,const basic_regex<C,Traits>& expression,const basic_string<C,FT,FA>& format,regex_constants::match_flag_type flags=regex_constants::match_default){basic_string<C> out;regex_replace(std::back_inserter(out),input,input+char_traits<C>::length(input),expression,format,flags);return out;}
template<class C,class Traits>
basic_string<C> regex_replace(const C* input,const basic_regex<C,Traits>& expression,const C* format,regex_constants::match_flag_type flags=regex_constants::match_default){basic_string<C> out;regex_replace(std::back_inserter(out),input,input+char_traits<C>::length(input),expression,format,flags);return out;}
}
namespace cx::regex {
template<cx::detail::regex::match_position I,class C,class Traits>
std::expected<std::regex_iterator<I,C,Traits>,std::regex_constants::error_type> try_begin(I first,I last,const std::basic_regex<C,Traits>& expression,std::regex_constants::match_flag_type flags=std::regex_constants::match_default){
    std::regex_iterator<I,C,Traits> result;auto initialized=result.__try_initialize(first,last,expression,flags);
    if(!initialized)return std::unexpected(initialized.error());return result;
}
template<cx::detail::regex::match_position I,class C,class Traits>
auto try_advance(std::regex_iterator<I,C,Traits>& iterator){return iterator.__try_increment();}
}
#include "regex_token.hpp"
