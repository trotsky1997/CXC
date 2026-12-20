#include <execution>
#include <array>
namespace ex=std::execution;
int main(){
    std::array<int,24> counts{};
    auto s=ex::starts_on(ex::get_parallel_scheduler(),ex::just(2))|
        ex::bulk(std::execution::par,24,[&](int n,int x) noexcept{counts[n]=n+x;});
    auto result=std::this_thread::sync_wait(std::move(s));
    if(!result||std::get<0>(*result)!=2)return 1;
    for(int i=0;i<24;++i)if(counts[i]!=i+2)return 2;
}
