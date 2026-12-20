#include <memory>
#include <utility>
static_assert(__cpp_lib_constexpr_memory>=202506L);
struct A { virtual constexpr ~A(){}; };
struct B : A { int v=3; };
struct E : std::enable_shared_from_this<E> { int x=6; };
struct Deleter { int* p; constexpr void operator()(int* v){ *p+=*v;delete v; } };
constexpr bool check() {
 std::weak_ptr<int> expired;
 int i=0;
 {
    std::shared_ptr<int> a(new int(5),Deleter{&i});
    if (!std::get_deleter<Deleter>(a) || std::get_deleter<Deleter>(a)->p!=&i) return false;
    expired=a;
    auto alias=a;
    if (!alias.owner_equal(a)||a.use_count()!=2 || expired.expired()) return false;
    if (*expired.lock()!=5 || alias.get()!=a.get()) return false;
    alias.reset(); if (!a || a.use_count()!=1) return false;
 }
 if(i!=5 || !expired.expired() || expired.lock()!=nullptr) return false;
 auto b=std::make_shared<B>();
 auto t=std::static_pointer_cast<A>(b);
 auto back=std::dynamic_pointer_cast<B>(t);
 if(back.get()!=b.get() || back->v!=3 || t.use_count()!=3) return false;
 auto e=std::allocate_shared<E>(std::allocator<E>{});
 if(e->shared_from_this().get()!=e.get() || e->weak_from_this().expired())return false;
 std::shared_ptr<int> p(std::make_unique<int>(4));
 auto q=std::make_shared_for_overwrite<int>();
 *q=9;
 p.swap(q);
 return *q==4 && *p==9;
}
static_assert(check());
int main(){return !check();}
