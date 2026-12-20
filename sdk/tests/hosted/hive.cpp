#include <hive>
#include <string>
#include <cassert>
#include <memory_resource>
static_assert(__cpp_lib_hive==202502);
static_assert(std::hive<int>::is_within_hard_limits({8,16}));
int main(){
    std::hive<int> h{4,2,1,2};
    const int* p=&*h.begin();
    auto i=h.get_iterator(p);
    for(int j=0;j<4000;++j)h.insert(j);
    if(&*i!=p||*i!=4)return 1;
    auto b=h.erase(i); if(b==h.end())return 2;
    std::pmr::monotonic_buffer_resource pool;
    std::pmr::hive<int> m(&pool);
    m.insert(4);if(*m.begin()!=4)return 3;
    int a[]={2,4,6};
    std::hive t(std::from_range,a);
    static_assert(std::same_as<decltype(t),std::hive<int>>);
    std::hive r(a,a+3);
    r.splice(t);
    r.sort();if(r.unique()!=3)return 4;
    return std::erase(r,4L)!=1;
}
