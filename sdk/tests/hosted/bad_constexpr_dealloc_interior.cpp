#include <memory>
struct B { int n; };struct D:B {int m;};
static_assert([]{std::allocator<D> a; D *p=a.allocate(2); a.deallocate(static_cast<D*>(static_cast<B*>(p+1)),1);return true;}());
