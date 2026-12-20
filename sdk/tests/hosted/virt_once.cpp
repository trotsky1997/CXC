int count;bool check(int v){count=count*10+v;return true;}
struct X{virtual int f(int x)pre(check(2)) post(r: check(5)&&r==7){return x;}};
struct Y:X{int f(int x)override pre(check(3))post(r: check(4)&&r==7){return x+1;}};
Y y;X& obj(){check(1);return y;} int main(){int n=5; int v=obj().f(++n);return n!=6||v!=7||count!=12345;}
