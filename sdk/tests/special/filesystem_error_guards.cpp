// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <exception>
#include <cx/freestanding.hpp>
[[noreturn]]static void rejected(){cx::rt::println("rejected");cxcrt_exit(0);}
int main(int argc,char** argv){
    if(argc!=2)return 1;std::set_terminate(rejected);
    if(argv[1][0]=='s'){std::filesystem::path p(std::string("bad\0path",8));(void)std::filesystem::file_size(p);}
    if(argv[1][0]=='u'){const char32_t bad[]{char32_t(0x110000),0};std::filesystem::path p(bad);(void)p;}
    return 2;
}
