int count;bool mark(int n){count=count*10+n;return true;}
struct X{virtual void f() pre(mark(1))post(mark(6)) {}};
struct Y{virtual void f() pre(mark(2))post(mark(5)) {}};
struct Z:X,Y{void f()override pre(mark(3))post(mark(4)) {}};
void run(X&x,Y&y){ x.f();y.f(); } int main(){Z z;run(z,z); return count!=13462345;}
