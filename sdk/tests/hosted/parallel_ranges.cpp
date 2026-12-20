#include <execution>
#include <algorithm>
#include <array>
#include <vector>
#include <list>
#include <memory>
#include <thread>
#include <atomic>
#include <iterator>
#include <span>
#include <ranges>
#include <functional>
static_assert(__cpp_lib_parallel_algorithm>=202506L);
namespace r=std::ranges;
using namespace std::execution;
template<class R> concept CanSort=requires(R& a){r::sort(par,a);};
static_assert(!CanSort<std::list<int>> && CanSort<std::array<int,4>>);
static_assert(std::same_as<decltype(r::find(par,std::array{1,2,3},2)),r::dangling>);
struct Row { int value; };
int main(){
    int a[]={1,2,3,4,5,6},b[2]{-1,-1},c[3]{-1,-1,-77};
    auto even=[](int x){return x%2==0;};
    auto f=r::copy_if(seq,a,b,even);
    if(f.in!=a+5 || f.out!=b+2 || b[0]!=2 || b[1]!=4)return 1;
    auto g=r::copy_if(par,a,a+6,b,b,even);
    if(g.in!=a+1 || g.out!=b)return 2;
    auto h=r::remove_copy_if(par_unseq,a,b,even);
    if(h.in!=a+4 || h.out!=b+2 || b[0]!=1 || b[1]!=3)return 3;
    auto q=r::partition_copy(seq,a,b,std::span(c,1),even);
    if(q.in!=a+2 || q.out1!=b+1 || std::to_address(q.out2)!=c+1 || b[0]!=2 || c[0]!=1)return 4;
    auto t=r::transform(unseq,a,a,std::span(c,2),std::plus<>{});
    if(t.in1!=a+2 || t.in2!=a+2 || std::to_address(t.out)!=c+2 || c[2]!=-77 || c[1]!=4)return 5;
    auto z=r::rotate_copy(seq,a,a+5,b);
    if(z.in1!=a+6 || z.in2!=a+1 || b[0]!=6 || b[1]!=1)return 6;
    auto rev=r::reverse_copy(seq,a,b);
    if(rev.in1!=a+6 || rev.in2!=a+4 || b[0]!=6 || b[1]!=5)return 7;
    int p[]={1,1,1,2,2,3};
    auto u=r::unique_copy(seq,p,b);
    if(u.in!=p+5 || b[0]!=1 || b[1]!=2)return 8;
    Row rows[]={{1},{2},{0}};
    if(r::sort(par,rows,r::less{},&Row::value)!=rows+3 || rows[2].value!=2)return 9;
    int d[]={2,3,7,10};
    auto su=r::set_union(seq,a,d,b);
    if(su.in1!=a+2 || su.in2!=d+1 || b[0]!=1 || b[1]!=2)return 10;
    auto mg=r::merge(seq,a,d,b);
    if(mg.in1!=a+2 || mg.in2!=d || b[1]!=2)return 11;
    auto sd=r::set_difference(seq,a,d,b);
    if(sd.in1!=a+4 || sd.in2!=d+2 || b[1]!=4)return 12;
    auto si=r::set_intersection(seq,a,d,b);
    if(si.in1!=a+3 || si.in2!=d+2 || b[0]!=2 || b[1]!=3)return 16;
    int* mem=std::allocator<int>{}.allocate(3);
    auto raw=r::uninitialized_copy(seq,a,a+6,mem,mem+3);
    if(raw.in!=a+3 || raw.out!=mem+3 || mem[2]!=3)return 13;
    r::destroy_n(par,mem,3);
    std::allocator<int>{}.deallocate(mem,3);
    std::vector<int> values(45001);
    r::fill(par,values,3);
    auto main_id=std::this_thread::get_id();
    std::atomic<bool> another=false;
    auto end=r::for_each(par,values,[&](int& v){
        if(std::this_thread::get_id()!=main_id)another.store(true,std::memory_order_relaxed);
        v*=2;
    });
    if(end!=values.end() || !another.load() || !r::all_of(seq,values,[](int x){return x==6;}))return 14;
    std::vector<int> output(43123,2);
    auto done=r::transform(par,values,output,[](int x){return x-1;});
    if(done.in!=values.begin()+43123||done.out!=output.end()||r::count(par,output,5)!=43123)return 15;
    return 0;
}
