// SPDX-License-Identifier: Apache-2.0
#include <chrono>
#include <thread>
int main(){
    using namespace std::chrono;
    std::this_thread::sleep_for(milliseconds(-1));
    auto start=steady_clock::now();
    std::this_thread::sleep_for(milliseconds(2));
    auto now=steady_clock::now();
    if(now<start+milliseconds(2))return 1;
    std::this_thread::sleep_until(now+milliseconds(1));
    return steady_clock::now()>=now+milliseconds(1)?42:2;
}
