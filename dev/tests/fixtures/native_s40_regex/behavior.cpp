// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include <type_traits>

namespace rc=std::regex_constants;
static_assert(std::is_same_v<std::make_unsigned_t<const char>,const unsigned char>);
int main() {
    const std::regex record(R"(^([a-z]+)\(([0-9]+)(?:,([0-9]+))?\)\s*:\s*(error|note):\s*(.*)$)",rc::icase);
    const std::regex copy(record);
    std::smatch m;
    const std::string line="Foo(7): Error: missing+record";
    if(!std::regex_match(line,m,copy) || m.size()!=6 || m.str(1)!="Foo" ||
       m[3].matched || m.position(3)!=-1 || m[5].str()!="missing+record")return 1;
    const std::regex version(R"((^|[-_])v?([0-9]{1,10}([.][0-9]{1,10}){1,4})$)");
    const std::string archive="package-v1.2.35";
    if(!std::regex_search(archive,m,version)||m[2].str()!="1.2.35"||m.prefix().str()!="package")return 2;
    if(std::regex_match("xx11",std::regex("^[0-9a-f]{4}$"))) return 3;
    const char text[]="a1 a1\nA2";
    std::cmatch captures;
    if(!std::regex_search(text,text+8,captures,std::regex(R"((\w\d) \1)")) || captures.str(1)!="a1")return 4;
    if(!std::regex_search(text+6,text+8,captures,std::regex("^A",rc::multiline),rc::match_prev_avail))return 5;
    if(std::regex_search(text+1,text+8,captures,std::regex("^1"),rc::match_prev_avail))return 6;
    if(!captures.ready()||!captures.empty())return 7;
    const char chars[]={'a','\0','b'};
    if(!std::regex_match(chars,chars+3,std::regex(chars,3)))return 8;
    const char high[]={static_cast<char>(0xff),'\0'};
    if(!std::regex_match(high,std::regex("\\xff")))return 9;
    if(std::regex_replace(std::string("a.b+c"),std::regex("([.+])"),"\\$1")!="a\\.b\\+c")return 10;
    if(std::regex_replace("b",std::regex("a*|b"),"_")!="___")return 11;
    const std::regex fields("[0-9]+");
    std::cregex_iterator cursor(text,text+8,fields),end;
    if(cursor==end||cursor->position()!=1)return 12;
    auto saved=cursor;
    ++cursor;
    if(cursor==end||cursor->position()!=4||saved->position()!=1)return 13;
    const std::regex split(" ");
    std::cregex_token_iterator token(text,text+5,split,-1),last;
    if(token==last||token->str()!="a1")return 14;
    ++token;
    if(token==last||token->str()!="a1"||++token!=last)return 15;
    return 42;
}
