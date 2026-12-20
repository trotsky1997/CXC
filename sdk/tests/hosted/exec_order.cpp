#include <thread>
#include <stop_token>
#include <execution>
#include <algorithm>
#include <vector>
int exec=42;
int main(){
    std::vector<int> v={3,1,2};
    std::sort(std::execution::seq,v.begin(),v.end());
    if (v[0]!=1)return 1;
    auto [n]=std::this_thread::sync_wait(std::execution::just(exec)).value();
    return n!=42;
}
