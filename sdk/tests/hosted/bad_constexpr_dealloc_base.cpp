#include <memory>
struct B { int n; }; struct D:B {int m;};
static_assert([]{std::allocator<D> a;D* p=a.allocate(1);std::allocator<B>{}.deallocate(p,1);return true;}());
