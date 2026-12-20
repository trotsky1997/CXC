import std;
static_assert([]{auto x=std::make_shared<int>(7);return *x==7 && x.use_count()==1;}());
static_assert(std::div(11,3).rem==2);
static_assert(std::nextup(0.)>0 && std::nextdown(0.)<0 && std::fmaximum_num(0.,1.)==1.);
static_assert(std::abs(std::complex<double>(3.,4.))==5.);
namespace s=std::simd;
using F4=s::vec<float,4>;
using C4=s::vec<std::complex<float>,4>;
static_assert(std::abs(C4(F4(3.f),F4(4.f)))[1]==5.f);
static_assert(std::sqrt(F4(16.f))[1]==4.f);
static_assert(std::simd::isfinite(s::sin(F4(.5f)))[1]);
using I=s::vec<int,4>;
using U=s::vec<unsigned,4>;
static_assert(s::iota<I>[3]==3);
static_assert(std::bit_reverse(U(1u))[3]==(1u<<31));
static_assert(s::compress(s::iota<I>,s::iota<I> > 1)[1]==3);
static_assert(std::expected<int,int>(42).has_error()==false);
static_assert(std::views::iota(2,6).at(2)==4);
constexpr std::pointer_tag_pair<int*,2> pair(nullptr,3);
static_assert(pair.tag()==3 && pair.pointer()==nullptr);
constexpr bool matrices() {
    using D=std::extents<int,2,2>;
    int a[4]={1,2,3,4},b[4]{};
    std::mdspan<int,D> x(a),y(b);
    std::copy(x,y);
    return b[3]==4;
}
static_assert(matrices());
static_assert([] {
    std::list<int> a{4,2,1};a.sort();a.pop_front();
    std::map<int,int> m{{1,10}};m.try_emplace(2,a.front());
    return m.at(2)==2&&m.lookup(1).value()==10;
}());
static_assert([] {
    std::atomic<int> x{1};
    std::atomic_store_add_explicit(&x,42,std::memory_order_relaxed);
    std::atomic_store_min(&x,12);
    x.store_xor(8);
    return x.load()==4;
}());
std::execution::task<int> task_value() {
    co_return co_await std::execution::just(42);
}
int main(){
    std::hive<int> storage{1,2,3};
    std::erase(storage,2);
    if (storage.size()!=2)return 5;
    auto [k]=std::this_thread::sync_wait(task_value()).value();
    if(k!=42)return 6;
    double raw[]={3,4};
    std::mdspan<double,std::extents<int,2>> v2(raw);
    if(std::linalg::dot(v2,v2)!=25.)return 7;
    std::array<unsigned,3> rnd{};
    std::mt19937 g{123};
    if(std::ranges::generate_random(rnd,g)!=rnd.end())return 8;

    std::map<int,int> m; m[1]=10;
    if (m.lookup(1).value()!=10) return 1;
    if (std::format("{}",1e5)!="100000") return 2;
    if (std::format("{}",std::error_code())!="system:0") return 3;
    std::jthread t(std::jthread::name_hint("cx.mod"),[]{});
    int a[]={1,2,3,4};
    int o[2]{};
    std::ranges::reverse_copy_truncated_result<int*,int*> reverse =
        std::ranges::reverse_copy(std::execution::par,a,o);
    if(reverse.in2!=a+2 || o[1]!=3)return 15;
    std::ranges::any_view<int> v=a;
    if (*v.begin()!=1) return 4;
    auto h=std::make_hazard_pointer();
    std::rcu_barrier();
    return 0;
}
