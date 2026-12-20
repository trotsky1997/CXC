#include <atomic>
int main(){
 volatile std::atomic<int> f{3};
 std::atomic_store_add(&f,2);
 std::atomic_store_or(&f,8);
 std::atomic_store_min_explicit(&f,12,std::memory_order_relaxed);
 std::atomic_store_max(&f,16);
 std::atomic_store_xor(&f,3);
 return f!=19;
}
