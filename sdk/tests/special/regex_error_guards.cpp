// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include <exception>
#include <cx/freestanding.hpp>
[[noreturn]]static void rejected(){cx::rt::println("rejected");cxcrt_exit(0);}
int main(int argc,char** argv){
    if(argc!=2)return 1;std::set_terminate(rejected);
    if(argv[1][0]=='p'){std::regex invalid("[");}
    if(argv[1][0]=='b'){cx::regex::limits limits;limits.steps=1;auto expression=cx::regex::try_compile(std::string_view("a+"),std::regex_constants::ECMAScript,limits);(void)std::regex_match("aaa",*expression);}
    return 2;
}
