int n=0; bool check(){return ++n>0;}
struct X{virtual void f()post(check())=0;};struct D:X{void f()override{}}; void call(X& x){x.f();} int main(){D d;call(d);return n!=1;}
