// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include <list>
#include "runtime_ieee_test.hpp"
namespace rc=std::regex_constants;
int main(){
    std::cmatch result;runtime_unit::expect(!result.ready()&&result.empty());
    const char text[]="prefix item-42 suffix";std::regex pair("([a-z]+)-([0-9]+)");
    runtime_unit::expect(std::regex_search(text,result,pair));
    runtime_unit::expect(result.ready()&&result.size()==3&&result.str()=="item-42");
    runtime_unit::expect(result.position()==7&&result.position(1)==7&&result.position(2)==12);
    runtime_unit::expect(result[1]=="item"&&result[2]=="42"&&result.prefix()=="prefix "&&result.suffix()==" suffix");
    runtime_unit::expect(result[2].first==text+12&&result[2].second==text+14);
    runtime_unit::expect(!result[9].matched&&result.length(9)==0&&result.position(9)==-1);
    runtime_unit::expect(!std::regex_match(text,result,pair)&&result.ready()&&result.empty());
    runtime_unit::expect(std::regex_match("ab",std::regex("a|ab")));
    runtime_unit::expect(std::regex_search("aaaa",result,std::regex("a+"))&&result.length()==4);
    runtime_unit::expect(std::regex_search("aaaa",result,std::regex("a+?"))&&result.length()==1);
    runtime_unit::expect(std::regex_match("aaab",std::regex("a{2,3}b"))&&!std::regex_match("aaaab",std::regex("a{2,3}b")));
    runtime_unit::expect(std::regex_match("aaab",std::regex("a{2,}b")));
    runtime_unit::expect(std::regex_match("abab",result,std::regex("(ab)\\1"))&&result[1]=="ab");
    runtime_unit::expect(std::regex_match("b",result,std::regex("(a)?b"))&&!result[1].matched);
    runtime_unit::expect(std::regex_match("",result,std::regex("(a?)*"))&&!result[1].matched);
    runtime_unit::expect(std::regex_match("aaa",result,std::regex("(a?)*"))&&result[1]=="a");
    runtime_unit::expect(std::regex_match("zaacbbbcac",result,std::regex("(z)((a+)?(b+)?(c))*")));
    runtime_unit::expect(!result[4].matched&&result[5]=="c");
    runtime_unit::expect(std::regex_match("Ab_19",std::regex("[[:alpha:]_]\\w*",rc::ECMAScript|rc::icase)));
    runtime_unit::expect(std::regex_match("_",std::regex("[A-z]",rc::ECMAScript|rc::icase)));
    runtime_unit::expect(std::regex_match(" \t42",std::regex("\\s+[0-9]+")));
    runtime_unit::expect(!std::regex_search("wordy",std::regex("\\bword\\b"))&&std::regex_search("a word!",std::regex("\\bword\\b")));
    runtime_unit::expect(!std::regex_search("x\ny",std::regex("^y$")));
    runtime_unit::expect(std::regex_search("x\ny",std::regex("^y$",rc::ECMAScript|rc::multiline)));
    runtime_unit::expect(!std::regex_search("xx42",std::regex("[0-9]+"),rc::match_continuous));
    runtime_unit::expect(!std::regex_search("",std::regex("a*"),rc::match_not_null));
    runtime_unit::expect(!std::regex_search("a",std::regex("^a"),rc::match_not_bol));
    runtime_unit::expect(std::regex_match("ab",result,std::regex("(a)(b)",rc::ECMAScript|rc::nosubs))&&result.size()==1);
    const char binary[]{'a',0,'b'};const char nul[]{0};
    runtime_unit::expect(std::regex_search(binary,binary+3,result,std::regex(nul,1))&&result.position()==1&&result.length()==1);
    std::list<char> letters{'a','b','4','2'};std::match_results<std::list<char>::const_iterator> linked;
    const auto& input=letters;
    runtime_unit::expect(std::regex_search(input.begin(),input.end(),linked,std::regex("[0-9]+"))&&linked.str()=="42"&&linked.position()==2);
    return runtime_unit::finish();
}
