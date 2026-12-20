#include <vector>
#include <ranges>
#include <stdexcept>
struct X{
 int n;
 static inline int live=0;
 X(int p):n(p){++live;}
 X(const X& x):n(x.n){if(n==42)throw std::runtime_error("copy");++live;}
 X(X&& x) noexcept:n(x.n){x.n=-1;++live;}
 X& operator=(X&&)=default;
 ~X(){--live;}
};
int main(){
 {
   std::vector<X> v;v.reserve(2);v.emplace_back(1);v.emplace_back(2);
   X a[]={7,8,42,9};
   auto r=a|std::views::filter([](const X&){return true;})|std::views::as_input|std::views::take(4);
   try{v.append_range(r);return 1;}catch(const std::runtime_error&){}
   if(v.size()!=2||v[0].n!=1||v[1].n!=2||X::live!=6)return 2;
 }
 return X::live;
}
