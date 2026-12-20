#include <atomic>
#include <concepts>
#if __cpp_lib_atomic_reductions != 202506L || __cpp_lib_atomic_min_max < 202506L
#error "C++26 atomic reductions"
#endif
template<class T> concept Bits = requires(T& t) {t.store_or(1);t.store_and(2);t.store_xor(3);};
template<class T> concept Adds = requires(T& t) {t.store_add(1);t.store_sub(1);};
template<class T> concept AddsFree = requires(T& t) {std::atomic_store_add(&t,1);};
static_assert(Bits<std::atomic<int>> && !Bits<std::atomic<double>>);
static_assert(!Bits<std::atomic<bool>> && !Bits<std::atomic<int*>>);
static_assert(Adds<std::atomic<int*>> && !AddsFree<std::atomic<bool>>);
static_assert(Adds<const std::atomic_ref<double>> && !Adds<std::atomic_ref<const int>>);
static_assert(Adds<volatile std::atomic<int>> == std::atomic<int>::is_always_lock_free);
static_assert(Adds<volatile std::atomic<long double>> == std::atomic<long double>::is_always_lock_free);
constexpr bool verify() {
 using namespace std;
 atomic<int> x{4};
 atomic_store_add(&x,2);
 atomic_store_sub_explicit(&x,3,memory_order_relaxed);
 x.store_max(19);x.store_min(8);
 atomic_store_or(&x,3);
 atomic_store_xor(&x,7);
 atomic_store_and_explicit(&x,9,memory_order_release);
 int value=2;
 const atomic_ref<int> y(value);
 y.store_add(4); y.store_xor(2);y.store_and(5);y.store_or(8);y.store_sub(1);
 y.store_min(10);y.store_max(11);
 return x==8 && y==11;
}
static_assert(verify());
int main(){return !verify();}
