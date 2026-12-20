int calls; bool check(){++calls;return true;}
struct Base{ virtual int f()const pre(check()) post(r: r==9 && check())=0;};
struct D:Base{ int f() const override{return 9;}};
int call(const Base& b){return b.f();}
int main(){ D d; return call(d)!=9 || calls!=2;}
