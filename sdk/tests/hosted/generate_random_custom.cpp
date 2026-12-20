#include <random>
#include <array>
struct Bulk{
    unsigned index=0, batches=0;
    static constexpr unsigned min(){return 0;}
    static constexpr unsigned max(){return ~0u;}
    unsigned operator()(){return index++;}
    template<class R> void generate_random(R&& r){++batches;for(auto& v:r)v=(*this)();}
};
struct Squared{
    int calls=0;
    unsigned operator()(Bulk& g){unsigned x=g();return x*x;}
    template<class R>void generate_random(R&& r,Bulk& g){++calls;for(auto& v:r)v=(*this)(g);}
};
int main(){
    std::array<unsigned,3> a;
    Bulk gen;
    Squared dist;
    std::ranges::generate_random(a,gen);
    if(gen.batches!=1 || a[2]!=2)return 1;
    if(std::ranges::generate_random(a.begin(),a.end(),gen,dist)!=a.end())return 2;
    return gen.batches!=1 ||dist.calls!=1 ||a[2]!=25 ||gen.index!=6;
}
