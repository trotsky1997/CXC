// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main(){
    const std::string route="/items/42";std::smatch result;
    std::regex expression("^/items/([0-9]+)$",std::regex_constants::ECMAScript|std::regex_constants::optimize);
    runtime_unit::expect(std::regex_match(route,result,expression)&&result[1]=="42"&&result.position(1)==7);
    auto invalid=cx::regex::try_compile(std::string_view("["));
    runtime_unit::expect(!invalid&&invalid.error()==std::regex_constants::error_brack);
    runtime_unit::expect(std::regex_replace(route,expression,"id=$1")=="id=42");
    std::sregex_iterator current(route.begin(),route.end(),expression),end;
    runtime_unit::expect(current!=end&&(*current)[1]=="42");++current;runtime_unit::expect(current==end);
    std::sregex_token_iterator token(route.begin(),route.end(),expression,1),token_end;
    runtime_unit::expect(token!=token_end&&token->str()=="42");++token;runtime_unit::expect(token==token_end);
    return runtime_unit::finish();
}
