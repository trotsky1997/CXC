// SPDX-License-Identifier: Apache-2.0
#include <future>
int main(){
    std::promise<int> p;
    auto v=p.get_future();
    if(!v.valid()||v.wait_for(std::chrono::milliseconds(0))!=std::future_status::timeout)return 1;
    p.set_value(42);
    if(v.wait_for(std::chrono::milliseconds(1))!=std::future_status::ready)return 2;
    int i=v.get();
    return v.valid()?3:i;
}
