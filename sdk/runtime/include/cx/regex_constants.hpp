// SPDX-License-Identifier: Apache-2.0
#pragma once
#if defined(CX_RT_NATIVE_REGEX)
#include <stdexcept>
#else
#include "stdexcept.hpp"
#endif
namespace std::regex_constants {
enum syntax_option_type:unsigned {ECMAScript=1,basic=2,extended=4,awk=8,grep=16,egrep=32,
    icase=64,nosubs=128,optimize=256,collate=512,multiline=1024};
constexpr syntax_option_type operator|(syntax_option_type a,syntax_option_type b)noexcept{return static_cast<syntax_option_type>(unsigned(a)|unsigned(b));}
constexpr syntax_option_type operator&(syntax_option_type a,syntax_option_type b)noexcept{return static_cast<syntax_option_type>(unsigned(a)&unsigned(b));}
constexpr syntax_option_type operator^(syntax_option_type a,syntax_option_type b)noexcept{return static_cast<syntax_option_type>(unsigned(a)^unsigned(b));}
constexpr syntax_option_type operator~(syntax_option_type a)noexcept{return static_cast<syntax_option_type>(~unsigned(a));}
constexpr syntax_option_type& operator|=(syntax_option_type& a,syntax_option_type b)noexcept{return a=a|b;}
constexpr syntax_option_type& operator&=(syntax_option_type& a,syntax_option_type b)noexcept{return a=a&b;}
constexpr syntax_option_type& operator^=(syntax_option_type& a,syntax_option_type b)noexcept{return a=a^b;}
enum match_flag_type:unsigned {match_default=0,match_not_bol=1,match_not_eol=2,match_not_bow=4,match_not_eow=8,
    match_any=16,match_not_null=32,match_continuous=64,match_prev_avail=128,
    format_default=0,format_sed=256,format_no_copy=512,format_first_only=1024};
constexpr match_flag_type operator|(match_flag_type a,match_flag_type b)noexcept{return static_cast<match_flag_type>(unsigned(a)|unsigned(b));}
constexpr match_flag_type operator&(match_flag_type a,match_flag_type b)noexcept{return static_cast<match_flag_type>(unsigned(a)&unsigned(b));}
constexpr match_flag_type operator^(match_flag_type a,match_flag_type b)noexcept{return static_cast<match_flag_type>(unsigned(a)^unsigned(b));}
constexpr match_flag_type operator~(match_flag_type a)noexcept{return static_cast<match_flag_type>(~unsigned(a));}
constexpr match_flag_type& operator|=(match_flag_type& a,match_flag_type b)noexcept{return a=a|b;}
constexpr match_flag_type& operator&=(match_flag_type& a,match_flag_type b)noexcept{return a=a&b;}
constexpr match_flag_type& operator^=(match_flag_type& a,match_flag_type b)noexcept{return a=a^b;}
enum error_type {error_collate,error_ctype,error_escape,error_backref,error_brack,error_paren,error_brace,
    error_badbrace,error_range,error_space,error_badrepeat,error_complexity,error_stack};
}
namespace cx::regex {
struct limits {
    std::size_t pattern_units=4096,instructions=32768,captures=128,nesting=128,repeat=1024;
    std::size_t input_units=1048576,steps=1000000,backtrack_states=1024;
};
}
namespace cx::detail::regex {
inline const char* error_text(std::regex_constants::error_type value)noexcept{
    using namespace std::regex_constants;
    switch(value){
    case error_collate:return "regex collation is not supported by the native classic profile";
    case error_ctype:return "unknown character class or unsupported regex grammar";
    case error_escape:return "invalid or unsupported regex escape";
    case error_backref:return "invalid regex backreference";
    case error_brack:return "unclosed regex character class";
    case error_paren:return "unclosed group or unsupported regex assertion";
    case error_brace:return "unmatched regex brace";
    case error_badbrace:return "invalid regex repetition bounds";
    case error_range:return "invalid regex character range";
    case error_space:return "regex program or state capacity exceeded";
    case error_badrepeat:return "invalid regex quantifier";
    case error_complexity:return "regex execution budget exceeded";
    case error_stack:return "regex nesting budget exceeded";
    }return "regex error";
}
// One past the last standard error fits in the unfixed enumeration's
// value range, unlike casting a negative integer to this enum.
inline constexpr auto no_error=static_cast<std::regex_constants::error_type>(
    static_cast<int>(std::regex_constants::error_stack)+1);
}
namespace std {
class regex_error:public runtime_error {
    regex_constants::error_type code_;
public:
    explicit regex_error(regex_constants::error_type code):runtime_error(cx::detail::regex::error_text(code)),code_(code){}
    regex_constants::error_type code()const noexcept{return code_;}
};
}
namespace cx::detail::regex {
[[noreturn]]inline void fail(std::regex_constants::error_type code){
#if defined(__cpp_exceptions)
    throw std::regex_error(code);
#else
    (void)code;std::terminate();
#endif
}
}
