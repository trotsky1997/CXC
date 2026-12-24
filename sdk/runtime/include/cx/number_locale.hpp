// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "locale.hpp"
#include <limits>

namespace cx::detail::locales {
class grouping_cursor {
    const std::string& pattern_;
    std::size_t index_=0,previous_=0;
    bool stopped_=false;
public:
    explicit grouping_cursor(const std::string& pattern)noexcept:pattern_(pattern){}
    std::size_t next()noexcept{
        if(stopped_)return std::size_t(-1);
        auto value=index_<pattern_.size()?std::size_t(static_cast<unsigned char>(pattern_[index_++])):previous_;
        if(!value)value=previous_;
        if(!value||value>=std::size_t(std::numeric_limits<char>::max())){stopped_=true;return std::size_t(-1);}
        previous_=value;return value;
    }
};
inline bool valid_grouping(const std::vector<std::size_t>& groups,const std::string& pattern)noexcept{
    if(groups.size()<2)return true;
    for(auto size:groups)if(!size)return false;
    grouping_cursor cursor(pattern);
    for(auto index=groups.size()-1;index>0;--index){const auto expected=cursor.next();if(expected==std::size_t(-1)||groups[index]!=expected)return false;}
    const auto left=cursor.next();return left==std::size_t(-1)||groups[0]<=left;
}
inline bool grouping_enabled(const std::string& pattern)noexcept{
    grouping_cursor cursor(pattern);return cursor.next()!=std::size_t(-1);
}
template<class C>
std::basic_string<C> number(std::string_view body,const std::locale& selected,bool grouped,bool fraction=false,bool hexadecimal=false){
    const auto& characters=std::use_facet<std::ctype<C>>(selected);
    const auto& punctuation=std::use_facet<std::numpunct<C>>(selected);
    std::size_t integer_size=body.size();
    if(fraction)for(std::size_t i=0;i<body.size();++i)
        if(body[i]=='.'||(hexadecimal?(body[i]=='p'||body[i]=='P'):(body[i]=='e'||body[i]=='E'))){integer_size=i;break;}
    std::vector<std::size_t> cuts;
    if(grouped&&integer_size){
        const auto pattern=punctuation.grouping();grouping_cursor cursor(pattern);auto remaining=integer_size;
        for(;;){const auto count=cursor.next();if(count==std::size_t(-1)||remaining<=count)break;remaining-=count;cuts.push_back(remaining);}
    }
    std::basic_string<C> result;
    for(std::size_t i=0;i<body.size();++i){
        if(!cuts.empty()&&i==cuts.back()){result.push_back(punctuation.thousands_sep());cuts.pop_back();}
        result.push_back(fraction&&body[i]=='.'?punctuation.decimal_point():characters.widen(body[i]));
    }
    return result;
}
}
