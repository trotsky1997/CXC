// SPDX-License-Identifier: Apache-2.0
#include <locale>
#include <new>
#include <typeinfo>
#include "runtime_ieee_test.hpp"
int main(){
    const auto& classic=std::locale::classic();
    runtime_unit::expect(classic.name()=="C"&&std::locale("C")==classic&&std::locale("POSIX")==classic);
    runtime_unit::expect(std::has_facet<std::ctype<char>>(classic)&&std::has_facet<std::ctype<wchar_t>>(classic));
    runtime_unit::expect(std::has_facet<std::numpunct<char>>(classic)&&std::has_facet<std::collate<wchar_t>>(classic));
    const auto& chars=std::use_facet<std::ctype<char>>(classic);
    runtime_unit::expect(chars.is(std::ctype_base::alpha,'A')&&!chars.is(std::ctype_base::digit,'A'));
    runtime_unit::expect(chars.is(std::ctype_base::blank,'\t')&&!chars.is(std::ctype_base::blank,'\n'));
    runtime_unit::expect(chars.tolower('Q')=='q'&&chars.toupper('q')=='Q');
    const char values[]{'a','1',' ','!'};std::ctype_base::mask masks[4]{};chars.is(values,values+4,masks);
    runtime_unit::expect((masks[0]&std::ctype_base::alpha)!=0&&(masks[1]&std::ctype_base::digit)!=0);
    runtime_unit::expect(chars.scan_is(std::ctype_base::space,values,values+4)==values+2);
    runtime_unit::expect(chars.scan_not(std::ctype_base::alpha,values,values+4)==values+1);
    char change[]{'A','b','C'};chars.tolower(change,change+3);runtime_unit::expect(change[0]=='a'&&change[2]=='c');
    const auto& wide=std::use_facet<std::ctype<wchar_t>>(classic);
    const char letters[]{'a','b','c'};wchar_t widened[3]{};wide.widen(letters,letters+3,widened);
    runtime_unit::expect(widened[0]==L'a'&&widened[2]==L'c'&&wide.narrow(L'雪','?')=='?');
    runtime_unit::expect(std::isalpha('a',classic)&&std::isspace(L'\n',classic)&&std::tolower(L'Z',classic)==L'z');
    const auto& punctuation=std::use_facet<std::numpunct<char>>(classic);
    runtime_unit::expect(punctuation.decimal_point()=='.'&&punctuation.grouping().empty()&&punctuation.truename()=="true"&&punctuation.falsename()=="false");
    const auto& order=std::use_facet<std::collate<char>>(classic);
    const char first[]{'a','b'},second[]{'a','c'};
    runtime_unit::expect(order.compare(first,first+2,second,second+2)<0&&order.transform(first,first+2)=="ab");
    runtime_unit::expect(classic(std::string("ab"),std::string("ac")));
    std::exception base;std::bad_cast missing;std::bad_typeid type;std::bad_alloc allocation;std::bad_array_new_length length;
    runtime_unit::expect(base.what()[0]!=0&&missing.what()[0]!=0&&type.what()[0]!=0&&allocation.what()[0]!=0&&length.what()[0]!=0);
    return runtime_unit::finish();
}
