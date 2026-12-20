#include <atomic>
static_assert(__cpp_lib_constexpr_atomic>=202411L);
constexpr bool verify(){
 using namespace std;
 atomic_flag f;
 if(atomic_flag_test_and_set(&f)||!atomic_flag_test_explicit(&f,memory_order_relaxed))return false;
 atomic_flag_wait(&f,false);atomic_flag_clear(&f);atomic_flag_notify_all(&f);
 if(f.test()||f.test_and_set())return false;
 f.clear();f.wait(true);f.notify_one();
 atomic<int> i{2};
 atomic_store(&i,42);atomic_wait(&i,0);atomic_notify_one(&i);atomic_notify_all(&i);
 int expected=41;
 if(atomic_compare_exchange_weak(&i,&expected,4)||expected!=42)return false;
 return atomic_fetch_add(&i,1)==42 && atomic_fetch_and(&i,2)==43 && atomic_exchange(&i,5)==2 && atomic_load(&i)==5;
}
static_assert(verify());
int main(){return !verify();}
