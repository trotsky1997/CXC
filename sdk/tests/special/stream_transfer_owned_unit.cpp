// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <spanstream>
#include <fstream>
#include <filesystem>
#include "runtime_ieee_test.hpp"

struct failed_input:std::streambuf {
    bool __io_failed()const noexcept override{return true;}
};

int main(){
    {
        const char data[]={'a','\0','b','\n','c'};
        std::istringstream source(std::string(data,sizeof(data)));std::ostringstream destination;
        destination.width(12);destination<<source.rdbuf();
        runtime_unit::expect(destination.str()==std::string(data,sizeof(data))&&destination.good()&&destination.width()==12);
        runtime_unit::expect(!source.eof()&&source.gcount()==0);
        std::istringstream other(" text\tmore\n");std::stringbuf collected;
        other>>&collected;
        runtime_unit::expect(collected.str()==" text\tmore\n"&&other.eof()&&!other.fail()&&other.gcount()==0);
    }
    {
        char output[2]{};std::spanbuf bounded(std::span<char>(output),std::ios::out);
        std::istringstream source("abc");std::ostream destination(&bounded);destination<<source.rdbuf();
        runtime_unit::expect(output[0]=='a'&&output[1]=='b'&&source.peek()=='c');
        runtime_unit::expect(!destination.fail());
        char second_output[2]{};std::spanbuf second(std::span<char>(second_output),std::ios::out);
        std::istringstream input("zabc");runtime_unit::expect(input.get()=='z'&&input.gcount()==1);
        input>>&second;
        runtime_unit::expect(second_output[0]=='a'&&second_output[1]=='b'&&input.good()&&input.gcount()==1);
        runtime_unit::expect(input.peek()=='c');
    }
    {
        std::istringstream input("abc\nrest");std::stringbuf collected;
        input.get(collected);
        runtime_unit::expect(collected.str()=="abc"&&input.good()&&input.gcount()==3);
        runtime_unit::expect(input.peek()=='\n');
        input.get(collected);
        runtime_unit::expect(input.fail()&&input.gcount()==0&&collected.str()=="abc");
        input.clear();runtime_unit::expect(input.get()=='\n');input.get(collected);
        runtime_unit::expect(input.eof()&&!input.fail()&&input.gcount()==4&&collected.str()=="abcrest");
        std::istringstream custom("left|right");std::stringbuf left;custom.get(left,'|');
        runtime_unit::expect(left.str()=="left"&&custom.gcount()==4&&custom.get()=='|');
    }
    {
        std::stringbuf empty;std::ostringstream output;output<<&empty;
        runtime_unit::expect(output.fail()&&!output.bad());
        std::ostringstream null_output;null_output<<static_cast<std::streambuf*>(nullptr);
        runtime_unit::expect(null_output.bad());
        std::istringstream empty_input;std::stringbuf target;empty_input>>&target;
        runtime_unit::expect(empty_input.fail()&&empty_input.eof());
        std::istringstream null_input("kept");null_input>>static_cast<std::streambuf*>(nullptr);
        runtime_unit::expect(null_input.fail()&&!null_input.bad());null_input.clear();runtime_unit::expect(null_input.get()=='k');
        failed_input broken;std::ostringstream broken_output;broken_output<<&broken;
        runtime_unit::expect(broken_output.bad());
        std::istream broken_input(&broken);broken_input>>&target;runtime_unit::expect(broken_input.bad());
    }
    {
        std::wistringstream source(L"wide|tail");std::wstringbuf before;source.get(before,L'|');
        runtime_unit::expect(before.str()==L"wide"&&source.gcount()==4&&source.get()==L'|');
        std::wostringstream destination;destination<<source.rdbuf();
        runtime_unit::expect(destination.str()==L"tail"&&!destination.fail());
    }
    {
        const std::filesystem::path path("cx-stream-transfer-owned.tmp");
        const char data[]={'a','\0','b','\n','r','e','s','t'};
        std::ofstream output(path,std::ios::binary|std::ios::trunc);output.write(data,sizeof(data));output.close();
        runtime_unit::expect(!output.fail());
        std::ifstream input(path,std::ios::binary);std::ostringstream contents;contents<<input.rdbuf();
        runtime_unit::expect(!contents.fail()&&contents.str()==std::string(data,sizeof(data)));
        input.close();std::error_code error;runtime_unit::expect(std::filesystem::remove(path,error)&&!error);
    }
    return runtime_unit::finish();
}
