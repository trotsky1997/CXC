// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "regex_iteration.hpp"

namespace std {
template<cx::detail::regex::match_position I,class C=cx::detail::regex::code_unit_t<I>,class Traits=regex_traits<C>>class regex_token_iterator {
    using position_iterator=regex_iterator<I,C,Traits>;
    position_iterator position_;
    vector<int> selectors_;
    sub_match<I> token_;
    size_t selected_=0;
    enum class stage {end,match,suffix};
    stage stage_=stage::end;
    bool unmatched_=false;
    void choose(){token_=selectors_[selected_]==-1?position_->prefix():(*position_)[static_cast<size_t>(selectors_[selected_])];}
public:
    using regex_type=basic_regex<C,Traits>;using value_type=sub_match<I>;using difference_type=ptrdiff_t;
    using pointer=const value_type*;using reference=const value_type&;
    using iterator_category=forward_iterator_tag;using iterator_concept=forward_iterator_tag;
    regex_token_iterator()noexcept=default;
    regex_token_iterator(I first,I last,const regex_type& expression,int submatch=0,regex_constants::match_flag_type flags=regex_constants::match_default)
        :regex_token_iterator(first,last,expression,vector<int>(1,submatch),flags){}
    regex_token_iterator(I first,I last,const regex_type& expression,const vector<int>& submatches,regex_constants::match_flag_type flags=regex_constants::match_default){
        auto result=__try_initialize(first,last,expression,submatches,flags);if(!result)cx::detail::regex::fail(result.error());
    }
    regex_token_iterator(I first,I last,const regex_type& expression,initializer_list<int> submatches,regex_constants::match_flag_type flags=regex_constants::match_default)
        :regex_token_iterator(first,last,expression,vector<int>(submatches),flags){}
    template<size_t N>regex_token_iterator(I first,I last,const regex_type& expression,const int(&submatches)[N],regex_constants::match_flag_type flags=regex_constants::match_default)
        :regex_token_iterator(first,last,expression,vector<int>(submatches,submatches+N),flags){}
    regex_token_iterator(I,I,const regex_type&&,int=0,regex_constants::match_flag_type=regex_constants::match_default)=delete;
    regex_token_iterator(I,I,const regex_type&&,const vector<int>&,regex_constants::match_flag_type=regex_constants::match_default)=delete;
    regex_token_iterator(I,I,const regex_type&&,initializer_list<int>,regex_constants::match_flag_type=regex_constants::match_default)=delete;
    template<size_t N>regex_token_iterator(I,I,const regex_type&&,const int(&)[N],regex_constants::match_flag_type=regex_constants::match_default)=delete;
    reference operator*()const noexcept{return token_;}
    pointer operator->()const noexcept{return &token_;}
    regex_token_iterator& operator++(){auto next=__try_increment();if(!next)cx::detail::regex::fail(next.error());return *this;}
    regex_token_iterator operator++(int){auto previous=*this;++*this;return previous;}
    expected<bool,regex_constants::error_type> __try_initialize(I first,I last,const regex_type& expression,const vector<int>& selectors,regex_constants::match_flag_type flags){
        stage_=stage::end;position_={};selectors_=selectors;selected_=0;unmatched_=false;
        for(int selector:selectors_){if(selector<-1)return unexpected(regex_constants::error_backref);if(selector==-1)unmatched_=true;}
        if(selectors_.empty())return false;
        auto initialized=position_.__try_initialize(first,last,expression,flags);
        if(!initialized)return unexpected(initialized.error());
        if(*initialized){stage_=stage::match;choose();}
        else if(unmatched_){stage_=stage::suffix;token_.first=first;token_.second=last;token_.matched=first!=last;}
        return stage_!=stage::end;
    }
    expected<bool,regex_constants::error_type> __try_increment(){
        if(stage_==stage::end)return false;
        if(stage_==stage::suffix){stage_=stage::end;return false;}
        if(selected_+1<selectors_.size()){++selected_;choose();return true;}
        const auto suffix=position_->suffix();selected_=0;
        auto next=position_.__try_increment();
        if(!next){stage_=stage::end;return unexpected(next.error());}
        if(*next){choose();return true;}
        if(unmatched_&&suffix.length()!=0){stage_=stage::suffix;token_=suffix;return true;}
        stage_=stage::end;return false;
    }
    friend bool operator==(const regex_token_iterator& a,const regex_token_iterator& b){
        if(a.stage_==stage::end||b.stage_==stage::end)return a.stage_==b.stage_;
        if(a.stage_==stage::suffix||b.stage_==stage::suffix)return a.stage_==b.stage_&&a.token_==b.token_;
        return a.position_==b.position_&&a.selected_==b.selected_&&a.selectors_==b.selectors_;
    }
};
using cregex_token_iterator=regex_token_iterator<const char*>;
using sregex_token_iterator=regex_token_iterator<string::const_iterator>;
#if !defined(CX_RT_NATIVE_REGEX)
using wcregex_token_iterator=regex_token_iterator<const wchar_t*>;
using wsregex_token_iterator=regex_token_iterator<wstring::const_iterator>;
#endif
}
namespace cx::regex {
template<cx::detail::regex::match_position I,class C,class Traits>
std::expected<std::regex_token_iterator<I,C,Traits>,std::regex_constants::error_type> try_tokens(I first,I last,const std::basic_regex<C,Traits>& expression,const std::vector<int>& selectors,std::regex_constants::match_flag_type flags=std::regex_constants::match_default){
    std::regex_token_iterator<I,C,Traits> result;auto initialized=result.__try_initialize(first,last,expression,selectors,flags);
    if(!initialized)return std::unexpected(initialized.error());return result;
}
template<cx::detail::regex::match_position I,class C,class Traits>
auto try_tokens(I first,I last,const std::basic_regex<C,Traits>& expression,int selector=0,std::regex_constants::match_flag_type flags=std::regex_constants::match_default){return try_tokens(first,last,expression,std::vector<int>(1,selector),flags);}
template<cx::detail::regex::match_position I,class C,class Traits>
auto try_advance(std::regex_token_iterator<I,C,Traits>& iterator){return iterator.__try_increment();}
}
