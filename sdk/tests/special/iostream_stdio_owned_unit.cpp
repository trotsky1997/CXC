// SPDX-License-Identifier: Apache-2.0
#include <iostream>
#include <sstream>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
namespace { FILE* current=nullptr;FILE* resolve()noexcept{return current;} }
int main(){
    expect(std::cin.rdbuf()!=nullptr&&std::cout.rdbuf()!=nullptr&&std::cerr.rdbuf()!=nullptr&&std::clog.rdbuf()!=nullptr);
    expect(std::cin.tie()==&std::cout&&std::cerr.tie()==&std::cout&&(std::cerr.flags()&std::ios::unitbuf));
    std::stringbuf capture(std::ios::out);
    auto* original=std::cout.rdbuf(&capture);
    std::cout<<"captured "<<42<<std::endl;
    std::cout.rdbuf(original);
    expect(capture.str()=="captured 42\n");
    current=::fopen("iostream-owned-unit.tmp","w+");expect(current!=nullptr);
    if(current){
        {
            cx::detail::streams::stdio_streambuf buffer(resolve);std::iostream stream(&buffer);
            stream<<"value "<<17;stream.flush();expect(stream.good());
            expect(cx_fseek64(current,0,SEEK_SET)==0);
            std::string word;int value=0;stream>>word>>value;
            expect(word=="value"&&value==17&&!stream.fail());
        }
        expect(::fclose(current)==0);current=nullptr;
    }
    return runtime_unit::finish();
}
