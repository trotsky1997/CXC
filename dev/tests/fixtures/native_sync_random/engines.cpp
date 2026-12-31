// SPDX-License-Identifier: Apache-2.0
#include <random>
#include <cstdio>

template<class Engine> int sample(Engine engine) {
    for(int i=0;i<4096;++i) {
        unsigned long long value=engine();
        if(std::printf("%llu\n",value)<0)return 1;
    }
    auto copy=engine;
    if(copy!=engine)return 2;
    copy.discard(777);
    if(copy==engine)return 3;
    for(int i=0;i<777;++i)engine();
    return copy==engine?0:4;
}
int main(){
    std::mt19937 check;
    check.discard(9999);
    if(check()!=4123659995u)return 5;
    std::seed_seq seed{0u,1u,0x80000000u,0xffffffffu};
    if(int r=sample(std::mt19937(seed)))return 10+r;
    if(int r=sample(std::mt19937_64(seed)))return 20+r;
    if(int r=sample(std::mt19937(0xffffffffu)))return 30+r;
    if(int r=sample(std::mt19937_64(0xffffffffffffffffULL)))return 40+r;
    if(int r=sample(std::minstd_rand(0u)))return 50+r;
    if(int r=sample(std::minstd_rand0(1u)))return 60+r;
    return 42;
}
