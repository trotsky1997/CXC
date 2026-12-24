// SPDX-License-Identifier: Apache-2.0
#include <iomanip>
#include <sstream>
#include <spanstream>
#include <string_view>
#include "runtime_ieee_test.hpp"

int main(){
    {
        std::string text="a \"b\\c";
        const std::string immutable=text;
        std::ostringstream output;
        output<<std::quoted(text)<<' '<<std::quoted(immutable)<<' '<<std::quoted(text.c_str());
        runtime_unit::expect(output.str()=="\"a \\\"b\\\\c\" \"a \\\"b\\\\c\" \"a \\\"b\\\\c\"");
        std::istringstream input(output.str());std::string first,second,third;
        input>>std::quoted(first)>>std::quoted(second)>>std::quoted(third);
        runtime_unit::expect(!input.fail()&&first==text&&second==text&&third==text);
    }
    {
        std::ostringstream output;
        output<<std::setfill('_')<<std::setw(7)<<std::quoted("a")<<'|'
              <<std::left<<std::setw(7)<<std::quoted(std::string_view("b"))<<'|'
              <<std::internal<<std::setw(7)<<std::quoted("");
        runtime_unit::expect(output.str()=="____\"a\"|\"b\"____|_____\"\"");
        runtime_unit::expect(output.width()==0);
    }
    {
        std::istringstream input("  'a!'b!!c' rest");std::string text,plain;
        const auto flags=input.flags();input>>std::quoted(text,'\'','!')>>plain;
        runtime_unit::expect(text=="a'b!c"&&plain=="rest"&&!input.fail());
        runtime_unit::expect(input.flags()==flags);
        std::ostringstream output;output<<std::quoted(text,'\'','!');
        runtime_unit::expect(output.str()=="'a!'b!!c'");
    }
    {
        const char bytes[]={'a','\0','"','\\','z'};
        const std::string original(bytes,sizeof(bytes));
        std::ostringstream output;output<<std::quoted(std::string_view(bytes,sizeof(bytes)));
        runtime_unit::expect(output.str().size()==9);
        std::string decoded;std::istringstream input(output.str());input>>std::quoted(decoded);
        runtime_unit::expect(decoded==original&&!input.fail());
        std::string empty="old";std::istringstream empty_input("\"\"");empty_input>>std::quoted(empty);
        runtime_unit::expect(empty.empty()&&!empty_input.fail()&&!empty_input.eof());
    }
    {
        std::istringstream plain("abcdef tail");std::string text;
        plain>>std::setw(3)>>std::quoted(text);
        runtime_unit::expect(text=="abc"&&plain.width()==0&&plain.get()=='d');
        std::istringstream delimited("\"ab cd\" next");delimited>>std::setw(1)>>std::quoted(text);
        runtime_unit::expect(text=="ab cd"&&!delimited.fail()&&delimited.width()==1);
        std::istringstream no_skip(" \"value\"");no_skip>>std::noskipws>>std::quoted(text);
        runtime_unit::expect(no_skip.fail()&&!(no_skip.flags()&std::ios::skipws));
    }
    {
        for(const char* source:{"\"partial","\"partial\\"}){
            std::istringstream input(source);std::string text="old";const auto flags=input.flags();
            input>>std::quoted(text);
            runtime_unit::expect(input.fail()&&input.eof()&&text=="partial"&&input.flags()==flags);
            input.clear();input.str("\"ok\"");input>>std::quoted(text);
            runtime_unit::expect(text=="ok"&&!input.fail());
        }
        std::istringstream empty;std::string unchanged="kept";empty>>std::quoted(unchanged);
        runtime_unit::expect(empty.fail()&&empty.eof()&&unchanged=="kept");
    }
    {
        std::wstring text=L"wide \"\\\u03bb";
        std::wostringstream output;output<<std::quoted(text);
        std::wistringstream input(output.str());std::wstring decoded;
        input>>std::quoted(decoded);runtime_unit::expect(!input.fail()&&decoded==text);
        std::wostringstream custom;custom<<std::quoted(std::wstring_view(L"a'b!c"),L'\'',L'!');
        runtime_unit::expect(custom.str()==L"'a!'b!!c'");
    }
    {
        char small[3]{};std::ospanstream output{std::span<char>(small)};
        output<<std::setw(6)<<std::quoted("abc");
        runtime_unit::expect(output.bad()&&output.width()==0&&output.span().size()==3);
        std::ostringstream invalid;invalid<<std::quoted(static_cast<const char*>(nullptr));
        runtime_unit::expect(invalid.bad());
    }
    return runtime_unit::finish();
}
