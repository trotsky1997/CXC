#include <atomic>
constexpr bool verify(){
 int v[7]{};
 std::atomic<int*> p{v};
 std::atomic_store_add_explicit(&p,5,std::memory_order_acq_rel);
 std::atomic_store_sub(&p,1);
 std::atomic_store_max(&p,v+6);
 p.store_min(v+3);
 int *q=v+2;
 const std::atomic_ref<int*> r(q);
 r.store_add(3);r.store_sub(1);r.store_max(v+6);r.store_min(v+5);
 return p==v+3&&r==v+5;
}
static_assert(verify());
int main(){return !verify();}
