struct Base { virtual ~Base() = default; };
struct A : Base { int value = 42; };
struct B : Base {};
int f(Base& v) {
    return match (v) { case A& a => a.value; case B => 7; case _ => 0; };
}
int main() { Base x; A y; B z; return f(x)!=0 || f(y)!=42 || f(z)!=7; }
