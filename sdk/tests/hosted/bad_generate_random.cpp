#include <random>
struct Generator{int operator()(){return 3;}};
int a[2];
auto result=std::ranges::generate_random(a,Generator{});
