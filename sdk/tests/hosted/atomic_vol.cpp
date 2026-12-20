#include <atomic>
int main(){
    int a[6]{};
    volatile std::atomic<int*> p{a};
    int* expected = a;
    if(!p.compare_exchange_strong(expected,a+1))return 1;
    if(p.fetch_add(2)!=a+1 || p.load()!=a+3)return 2;
    p.store(a);
    return p.exchange(nullptr)!=a;
}
