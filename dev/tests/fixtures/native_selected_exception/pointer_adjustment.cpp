// SPDX-License-Identifier: Apache-2.0
#include <exception>
struct A {int a;};
struct B {int b;};
struct Derived : A,B {};
int main(){
    Derived d{{8},{42}};
    std::exception_ptr p;
    try{throw &d;}
    catch(const B* b){if(b!=static_cast<const B*>(&d))return 1;p=std::current_exception();}
    try{std::rethrow_exception(p);}
    catch(A* a){if(a!=static_cast<A*>(&d))return 2;}
    try{std::rethrow_exception(p);}
    catch(Derived* b){if(b!=&d)return 3;return b->b;}
    return 4;
}
