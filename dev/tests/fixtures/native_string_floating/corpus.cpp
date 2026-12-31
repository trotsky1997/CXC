// SPDX-License-Identifier: Apache-2.0
#if FIRST == 1
#include <charconv>
#endif
#include <string>
#if FIRST == 2 || defined(CX_COMPARE_SHORTEST)
#include <charconv>
#endif
#include <bit>
#include <cstdint>
#include <unistd.h>

namespace {
char output[32768];
unsigned used;
bool flush() {
    unsigned offset=0;
    while(offset<used) {
        const auto n=write(1,output+offset,used-offset);
        if(n<=0)return false;
        offset+=static_cast<unsigned>(n);
    }
    used=0;
    return true;
}
template<class T> bool row(T value) {
#ifdef CX_COMPARE_SHORTEST
    char bytes[340];
    auto converted=std::to_chars(bytes,bytes+sizeof(bytes),value);
    if(converted.ec!=std::errc{})return false;
    const std::string text(bytes,static_cast<std::size_t>(converted.ptr-bytes));
#else
    const std::string text=std::to_string(value);
#endif
    if(text.empty() || text.size()>317 || text.c_str()[text.size()]!=0)return false;
#if FIRST && __cplusplus > 202302L
    char other[340];
    auto spelling=std::to_chars(other,other+sizeof(other),value);
    if(spelling.ec!=std::errc{} ||
       std::string_view(other,static_cast<std::size_t>(spelling.ptr-other))!=text)return false;
#endif
    if(used+text.size()+1>sizeof(output) && !flush())return false;
    for(char c:text)output[used++]=c;
    output[used++]='\n';
    return true;
}
}

int main() {
    const std::uint64_t doubles[]={
        0,0x8000000000000000ULL,1,0x8000000000000001ULL,0x000fffffffffffffULL,
        0x0010000000000000ULL,0x0010000000000001ULL,0x7fefffffffffffffULL,
        0xffefffffffffffffULL,0x7ff0000000000000ULL,0xfff0000000000000ULL,
        0x7ff8000000000001ULL,0xfff8000000000001ULL,0x7ff0000000000001ULL,
        0x3fefffffffffffffULL,0x3ff0000000000000ULL,0x3ff0000000000001ULL,
        0x3e7ad7f29abcaf48ULL,0x3ea0c6f7a0b5ed8dULL,0x3f80000000000000ULL,
        0x3f98000000000000ULL,0x433fffffffffffffULL,0x4340000000000000ULL
    };
    const std::uint32_t singles[]={
        0,0x80000000U,1,0x80000001U,0x007fffffU,0x00800000U,0x00800001U,
        0x7f7fffffU,0xff7fffffU,0x7f800000U,0xff800000U,0x7fc00001U,0xffc00001U,
        0x7f800001U,0x3f7fffffU,0x3f800000U,0x3f800001U,0x4b7fffffU,0x4b800000U
    };
    for(auto bits:doubles)if(!row(std::bit_cast<double>(bits)))return 1;
    for(auto bits:singles)if(!row(std::bit_cast<float>(bits)))return 2;
    for(int i=0;i<256;++i)if(!row(i/255.) || !row(i/255.f))return 3;
    for(int e=1;e<2047;++e) {
        const std::uint64_t base=static_cast<std::uint64_t>(e)<<52;
        if(!row(std::bit_cast<double>(base)) || !row(std::bit_cast<double>(base-1)))return 4;
    }
    for(unsigned e=1;e<255;++e) {
        const std::uint32_t base=e<<23;
        if(!row(std::bit_cast<float>(base)) || !row(std::bit_cast<float>(base+1)))return 5;
    }
    std::uint64_t seed=0x8100125839170248ULL;
    for(unsigned n=0;n<3072;++n) {
        seed=seed*6364136223846793005ULL+1442695040888963407ULL;
        if(!row(std::bit_cast<double>(seed)) || !row(std::bit_cast<float>(static_cast<std::uint32_t>(seed))))return 6;
    }
    return flush()?42:7;
}
