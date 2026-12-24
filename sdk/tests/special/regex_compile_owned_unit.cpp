// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include <type_traits>
#include "runtime_ieee_test.hpp"
namespace rc=std::regex_constants;
static_assert(std::is_base_of_v<std::runtime_error,std::regex_error>);
static void rejected(std::string_view pattern,rc::error_type error,rc::syntax_option_type flags=rc::ECMAScript){
    auto result=cx::regex::try_compile(pattern,flags);runtime_unit::expect(!result&&result.error()==error);
}
int main(){
    std::string source="([a-z]+)-([0-9]+)";std::regex expression(source);
    source.assign("changed");runtime_unit::expect(expression.mark_count()==2&&std::regex_match("name-42",expression));
    auto copy=expression;expression.assign("x");runtime_unit::expect(std::regex_match("name-42",copy)&&!std::regex_match("name-42",expression));
    std::regex moved(std::move(copy));runtime_unit::expect(std::regex_match("name-42",moved));
    std::regex empty;runtime_unit::expect(!std::regex_match("",empty));
    runtime_unit::expect(std::regex_match("",std::regex("")));
    rejected("(",rc::error_paren);rejected("[abc",rc::error_brack);
    rejected("[z-a]",rc::error_range);rejected("[a-\\d]",rc::error_range);rejected("[\\d-a]",rc::error_range);
    rejected("\\",rc::error_escape);rejected("\\1",rc::error_backref);rejected("(\\1)",rc::error_backref);
    rejected("a{3,2}",rc::error_badbrace);rejected("*a",rc::error_badrepeat);rejected("a**",rc::error_badrepeat);
    rejected("(?=a)",rc::error_paren);rejected("a",rc::error_ctype,rc::basic);rejected("a",rc::error_collate,rc::ECMAScript|rc::collate);
    rejected("[[:unknown:]]",rc::error_ctype);
    rc::error_type error;bool assigned=expression.__try_assign("[",error);
    runtime_unit::expect(!assigned&&error==rc::error_brack&&std::regex_match("x",expression));
    std::regex_traits<char> traits;
    const char digit_name[]="digit";auto digit=traits.lookup_classname(digit_name,digit_name+5);
    runtime_unit::expect(traits.isctype('7',digit)&&!traits.isctype('x',digit));
    runtime_unit::expect(traits.translate_nocase('A')=='a'&&traits.value('f',16)==15&&traits.value('8',8)==-1);
    std::wregex wide(L"(雪)[0-9]+");std::wcmatch result;
    runtime_unit::expect(std::regex_match(L"雪42",result,wide)&&result[1]==L"雪");
#if defined(__cpp_exceptions)
    bool caught=false;try {std::regex invalid("[");}catch(const std::regex_error& exception){caught=exception.code()==rc::error_brack;}
    runtime_unit::expect(caught);
#endif
    return runtime_unit::finish();
}
