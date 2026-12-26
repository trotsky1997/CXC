__attribute__((noinline)) bool yes(bool x){return x;}
__attribute__((noinline)) unsigned same(unsigned x){return x;}
extern "C" __attribute__((noinline)) int c_answer(int x){return x;}
int main(){
    unsigned value=same(42u);
    if(yes(true) && value==42u) return c_answer(42);
    return 0;
}
