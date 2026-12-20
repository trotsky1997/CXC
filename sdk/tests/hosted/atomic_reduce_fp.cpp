#include <atomic>
#include <limits>
template<class T> constexpr bool verify(T& x) {
 constexpr double nan=std::numeric_limits<double>::quiet_NaN();
 x.store(1);x.store_add(2.5);x.store_sub(.5);
 if(x.exchange(4)!=3)return false;
 if(x.fetch_min(nan)!=4||x.load()!=4)return false;
 x.store(nan);
 if(!__builtin_isnan(x.fetch_max(5.))||x.load()!=5.)return false;
 x.store(+0.);
 x.fetch_min(-0.);
 if(!__builtin_signbit(x.load()))return false;
 double want=+0.;
 if(x.compare_exchange_strong(want,1.)||!__builtin_signbit(want))return false;
 x.fetch_max(+0.);
 if(__builtin_signbit(x.load()))return false;
 x.store_min(-4);x.store_max(0.5);
 return (x+=1.5)==2 && (x-=.5)==1.5;
}
constexpr bool run(){
 std::atomic<double> x;
 double d=0;
 std::atomic_ref<double> y(d);
 return verify(x)&&verify(y);
}
static_assert(run());
int main(){return !run();}
