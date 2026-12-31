// SPDX-License-Identifier: Apache-2.0
#include <mutex>
#include <thread>
#include <atomic>
int main(){
    std::once_flag flag;
    std::atomic<int> attempts{0},caught{0},done{0};
    int observed=0;
    auto body=[&](int n) {
        if(++attempts==1){observed=21;throw 8;}
        observed+=n;
    };
    auto run=[&](){
        try{std::call_once(flag,body,21);if(observed==42)++done;}
        catch(int i){if(i==8)++caught;}
    };
    std::thread a(run),b(run);
    run();a.join();b.join();
    std::call_once(flag,body,2);
    return attempts.load()==2&&done.load()==2&&caught.load()==1?observed:1;
}
