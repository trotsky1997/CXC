// Deliberate fault injection into this test's own actual mapped allocation.
using usize=__SIZE_TYPE__;
extern "C" void* __cppgm_allocate(usize);
extern "C" void __cppgm_release(void*);
int main(){
    auto payload=static_cast<usize*>(__cppgm_allocate(1));
    if(!payload)return 2;
    payload[-1]=0; // test-only corrupted extent word, still mapped owner storage
    __cppgm_release(payload);
    return 1;
}
