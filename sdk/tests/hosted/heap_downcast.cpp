struct A { virtual constexpr ~A(){}; };
struct B : A { int v=3; };
struct Other : A {};
static_assert([]{B* x=new B(); A* p=x; bool eq=dynamic_cast<B*>(p)==x && !dynamic_cast<Other*>(p); delete x; return eq;}());
static_assert([]{struct S{B b;}; S* x=new S(); A* p=&x->b; bool eq=dynamic_cast<B*>(p)==&x->b; delete x; return eq;}());
