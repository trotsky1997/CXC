[[gnu::sysv_abi]] __attribute__((noinline)) int value(int x){return x;}
int main(){return value(42);}
