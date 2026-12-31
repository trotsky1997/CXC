#include <stdexcept>
#include <cstring>
int main(){
    // Exactly two initial immutable allocations; no message allocation
    // on Copy, Assignment or self-assignment. Physical trace separate
    // from the typed throw path and its runtime exception allocation.
    std::logic_error a("alpha");
    std::logic_error b("beta");
    {
        std::logic_error copy(a);
        if(copy.what()!=a.what())return 1;
        b=copy;
        if(b.what()!=a.what()||std::strcmp(b.what(),"alpha"))return 2;
        a=a;
    }
    if(std::strcmp(b.what(),"alpha"))return 3;
    return 42;
}
