#include <atomic>
void bad(const int& x){std::atomic_ref<const int>{x}.store_add(42);}
