// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <exception>
#include <cx/freestanding.hpp>
[[noreturn]]static void rejected(){cx::rt::println("rejected");cxcrt_exit(0);}
int main(int argc,char** argv){
    if(argc!=2)return 1;std::set_terminate(rejected);
    if(argv[1][0]=='s'){std::ostringstream output;output.exceptions(std::ios::failbit);output.setstate(std::ios::failbit);}
    if(argv[1][0]=='n'){std::ostream output(nullptr);output.exceptions(std::ios::badbit);}
    return 2;
}
