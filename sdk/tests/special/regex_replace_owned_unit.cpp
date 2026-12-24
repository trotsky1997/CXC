// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include "runtime_ieee_test.hpp"
namespace rc=std::regex_constants;
int main(){
    const std::regex fields("([a-z]+)=([0-9]+)");
    runtime_unit::expect(std::regex_replace("x=12 y=3",fields,"$1:$2")=="x:12 y:3");
    runtime_unit::expect(std::regex_replace("x=12 y=3",fields,"$1:$2",rc::format_first_only)=="x:12 y=3");
    runtime_unit::expect(std::regex_replace("x=12 y=3",fields,"$1:$2",rc::format_no_copy)=="x:12y:3");
    runtime_unit::expect(std::regex_replace("x=12 y=3",fields,"$1:$2",rc::format_no_copy|rc::format_first_only)=="x:12");
    runtime_unit::expect(std::regex_replace("nothing",fields,"X")=="nothing");
    runtime_unit::expect(std::regex_replace("nothing",fields,"X",rc::format_no_copy).empty());
    std::cmatch match;runtime_unit::expect(std::regex_search("pre x=12 post",match,fields));
    runtime_unit::expect(match.format("$`|$&|$1|$2|$'|$$")=="pre |x=12|x|12| post|$");
    runtime_unit::expect(match.format("\\2=\\1 [&]",rc::format_sed)=="12=x [x=12]");
    runtime_unit::expect(std::regex_replace("b",std::regex("a*"),"_")=="_b_");
    runtime_unit::expect(std::regex_replace("b",std::regex("a*"),"_",rc::format_first_only)=="_b");
    runtime_unit::expect(std::regex_replace("b",std::regex("a*|b"),"_")=="___");
    runtime_unit::expect(std::regex_replace("abcdefghij",std::regex("(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)"),"$10/$1")=="j/a");
    const char raw[]{'a',0,'b'};const char nul[]{0};
    runtime_unit::expect(std::regex_replace(std::string(raw,3),std::regex(nul,1),std::string("<zero>"))=="a<zero>b");
    const char text[]="a1 b2";char out[6]{'?','?','?','?','?','!'};
    auto after=std::regex_replace(out,text,text+5,std::regex("[0-9]"),"#");
    runtime_unit::expect(after==out+5&&std::string_view(out,5)=="a# b#"&&out[5]=='!');
    runtime_unit::expect(std::regex_replace(L"雪42",std::wregex(L"(雪)([0-9]+)"),L"$2:$1")==L"42:雪");
    return runtime_unit::finish();
}
