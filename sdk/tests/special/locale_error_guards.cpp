// SPDX-License-Identifier: Apache-2.0
#include <locale>
#include <exception>
#include <cx/freestanding.hpp>
struct missing:std::locale::facet{inline static std::locale::id id;};
[[noreturn]]static void rejected(){cx::rt::println("rejected");cxcrt_exit(0);}
int main(int argc,char** argv){
    if(argc!=2)return 1;std::set_terminate(rejected);
    if(argv[1][0]=='n'){std::locale unsupported("xx_Unsupported.UTF-8");}
    if(argv[1][0]=='f'){(void)std::use_facet<missing>(std::locale::classic());}
    return 2;
}
