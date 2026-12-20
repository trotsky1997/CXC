#include <algorithm>
#include <array>
#include <string>
#include <charconv>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <system_error>
#include <execution>
#include <expected>
#include <functional>
#include <iterator>
#include <mdspan>
#include <memory>
#include <numeric>
#include <new>
#include <optional>
#include <random>
#include <ranges>
#include <ratio>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <version>
static_assert(__cpp_lib_freestanding_random>=202502L);
static_assert(__cpp_lib_freestanding_charconv>=202306L);
static_assert(std::is_execution_policy_v<std::execution::sequenced_policy>);
static_assert(std::abs(-4)==4 && std::ldiv(-7L,3).rem==-1);
static_assert(std::lldiv(-7LL,3LL).quot==-2 && std::div(7,3).rem==1);
static_assert(std::char_traits<char>::length("CXC")==3);
static_assert(std::ratio_add<std::ratio<1,3>,std::ratio<2,3>>::num==1);
static_assert([]{
    int raw[]{2,1,4,3};
    std::ranges::sort(raw);
    std::mdspan<int,std::extents<int,2,2>> m(raw);
    std::optional<int&> r(m[1,0]);
    return *r==3 && std::accumulate(raw,raw+4,0)==10;
}());
static_assert([]{
    char text[12]{};
    auto x=std::to_chars(text,text+12,-1357);
    int y=0;
    auto z=std::from_chars(text,x.ptr,y);
    return x.ec==std::errc{} && z.ptr==x.ptr && y==-1357;
}());
template<class Engine>
[[gnu::noinline]] unsigned long long last_sample(){
    Engine e;
    for(int i=1;i<10000;++i)(void)e();
    return e();
}
static int compare(const void* a,const void* b) {
    int i=*static_cast<const int*>(a),j=*static_cast<const int*>(b);
    return (i>j)-(i<j);
}
static int check(){
    if(last_sample<std::minstd_rand0>()!=1043618065u)return 1;
    if(last_sample<std::mt19937>()!=4123659995u)return 2;
    if(last_sample<std::philox4x32>()!=1955073260u)return 3;
    if(last_sample<std::philox4x64>()!=3409172418970261260ull)return 4;
    alignas(64) int a[]={6,7,1,2,4,3,0,5};
    if(std::memalignment(a)<64)return 5;
    std::qsort(a,8,sizeof(int),compare);
    for(int i=0;i<8;++i)if(a[i]!=i)return 6;
#if !__STDC_HOSTED__
    char src[]="abcdef",copy[7]{};
    std::memcpy(copy,src,sizeof(src));
    std::memmove(copy+1,copy,5);
    if(std::memcmp(copy,"aabcde",6)!=0)return 8;
    std::memmove(copy,copy+1,5);
    std::memset(copy+5,static_cast<unsigned char>('f'),1);
    if(std::memcmp(copy,src,7)!=0)return 9;
#endif
    int k=5;
    if(std::bsearch(&k,a,8,sizeof(int),compare)!=a+5)return 7;
    return 0;
}
#if __STDC_HOSTED__
int main(){return check();}
#elif defined(_WIN32)
extern "C" [[noreturn]] __declspec(dllimport) void __stdcall ExitProcess(unsigned int);
extern "C" void cx_entry(){ExitProcess(check());}
#else
extern "C" __attribute__((force_align_arg_pointer)) void cx_entry(){
    int result=check();
    asm volatile("syscall" : : "a"(60), "D"(result) : "rcx","r11","memory");
    __builtin_unreachable();
}
#endif
