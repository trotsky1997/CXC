// SPDX-License-Identifier: Apache-2.0
#include <memory>
#include <utility>

namespace owner {
int swaps;
int log[2];
struct Dispose {
    int slot;
    explicit Dispose(int index) noexcept :slot(index){}
    Dispose(const Dispose&)=delete;
    Dispose(Dispose&&) noexcept=default;
    Dispose& operator=(const Dispose&)=delete;
    Dispose& operator=(Dispose&&)=delete;
    void operator()(int* p) const noexcept {log[slot]+=*p;delete p;}
};
void swap(Dispose& a,Dispose& b) noexcept {
    ++swaps;
    int prior=a.slot;a.slot=b.slot;b.slot=prior;
}
}
int main(){
    {
        std::unique_ptr<int,owner::Dispose> a(new int(11),owner::Dispose(0)),b(new int(22),owner::Dispose(1));
        a.swap(b);
        if(*a!=22 || *b!=11 || a.get_deleter().slot!=1 || b.get_deleter().slot!=0 || owner::swaps!=1)return 11;
        std::swap(a,b);
        if(*a!=11 || *b!=22 || owner::swaps!=2 || owner::log[0] || owner::log[1])return 12;
    }
    if(owner::log[0]!=11 || owner::log[1]!=22)return 13;
    auto a=std::make_unique<int>(17);
    std::unique_ptr<int> b;
    b.swap(a);
    b.swap(b);
    if(a || *b!=17)return 14;
    return 42;
}
