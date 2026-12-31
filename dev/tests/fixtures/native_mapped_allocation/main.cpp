// SPDX-License-Identifier: Apache-2.0
using usize=__SIZE_TYPE__;
extern "C" void* malloc(usize);
extern "C" void* calloc(usize,usize);
extern "C" void* realloc(void*,usize);
extern "C" void free(void*);
extern "C" int __cxa_thread_atexit(void (*)(void*),void*,void*) noexcept;
extern "C" void __cppgm_finish_thread() noexcept;
static int recorded;
static int token=42;
static void destructor(void* raw){recorded=*static_cast<int*>(raw);}
static bool exception_path(){
    try {throw 42;} catch(int n){return n==42;}
}
int main(){
    const usize huge=static_cast<usize>(-1);
    if(malloc(huge)||calloc(huge,2))return 1;
    free(nullptr);
    auto z=static_cast<unsigned char*>(malloc(0));
    auto p=static_cast<unsigned char*>(malloc(31));
    auto q=static_cast<unsigned char*>(calloc(3,7));
    if(!z||!p||!q||z==p||p==q||z==q)return 2;
    if((reinterpret_cast<usize>(z)|reinterpret_cast<usize>(p)|reinterpret_cast<usize>(q))&15)return 3;
    for(unsigned i=0;i<31;++i)p[i]=static_cast<unsigned char>(i+1);
    for(unsigned i=0;i<21;++i)if(q[i])return 4;
    if(realloc(p,huge)!=nullptr||p[0]!=1||p[30]!=31)return 5;
    auto grown=static_cast<unsigned char*>(realloc(p,8193));
    if(!grown)return 6;
    for(unsigned i=0;i<31;++i)if(grown[i]!=i+1)return 7;
    grown[8192]=42;
    if(grown[8192]!=42||realloc(grown,16)!=grown)return 8;
    free(grown);free(q);free(z);
    int* n=new int(42);
    if(!n||*n!=42)return 9;
    delete n;
    if(!exception_path())return 10;
    if(__cxa_thread_atexit(destructor,&token,nullptr))return 11;
    __cppgm_finish_thread();
    return recorded==42?42:12;
}
