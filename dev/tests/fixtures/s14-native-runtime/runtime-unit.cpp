// SPDX-License-Identifier: Apache-2.0
// Actual Native Course ordinary-runtime units with checked witnesses.
using Size=decltype(sizeof(0));
extern "C" void* malloc(Size) noexcept;
extern "C" void* calloc(Size,Size) noexcept;
extern "C" void* realloc(void*,Size) noexcept;
extern "C" void free(void*) noexcept;
extern "C" int atexit(void(*)()) noexcept;
extern "C" void abort() noexcept;
namespace {
int constructed=0,destroyed=0;
struct AllocationObject {
    int value;
    AllocationObject():value(29){++constructed;}
    ~AllocationObject(){if(value!=29)abort();++destroyed;}
};
bool allocation_unit() {
    int calls=0,releases=0;
    for(int round=0;round<4;++round) {
        unsigned char* p[64];
        for(int i=0;i<64;++i) {
            Size bytes=32+16*(i%4);
            p[i]=static_cast<unsigned char*>(malloc(bytes));++calls;
            if(!p[i])return false;
            for(int j=0;j<i;++j)if(p[i]==p[j])return false;
            p[i][0]=static_cast<unsigned char>(i+round+1);
            p[i][bytes-1]=static_cast<unsigned char>(i+100);
        }
        for(int i=0;i<64;++i) {
            Size bytes=32+16*(i%4);
            if(p[i][0]!=i+round+1||p[i][bytes-1]!=i+100)return false;
            free(p[i]);++releases;
        }
    }
    for(int i=0;i<4;++i) {
        auto* medium=static_cast<unsigned char*>(malloc(4096));++calls;
        if(!medium)return false;
        medium[0]=17;medium[4095]=19;
        if(medium[0]!=17||medium[4095]!=19)return false;
        free(medium);++releases;
        auto* large=static_cast<unsigned char*>(malloc(262144));++calls;
        if(!large)return false;
        large[0]=11;large[262143]=23;
        if(large[0]!=11||large[262143]!=23)return false;
        free(large);++releases;
    }
    auto* zero=static_cast<unsigned char*>(calloc(32,4));++calls;
    if(!zero)return false;
    for(int i=0;i<128;++i)if(zero[i]!=0)return false;
    for(int i=0;i<128;++i)zero[i]=static_cast<unsigned char>(i+1);
    auto* more=static_cast<unsigned char*>(realloc(zero,256));
    if(!more)return false;
    for(int i=0;i<128;++i)if(more[i]!=i+1)return false;
    free(more);++releases;
    if(malloc(Size(-1))!=nullptr||calloc(Size(-1),2)!=nullptr)return false;
    free(nullptr);
    for(int i=0;i<64;++i) {
        auto* x=new AllocationObject;
        if(x->value!=29)return false;
        delete x;
    }
    auto* xs=new AllocationObject[8];
    for(int i=0;i<8;++i)if(xs[i].value!=29)return false;
    delete[] xs;
    return calls==265&&releases==265&&constructed==72&&destroyed==72;
}
int trace=0,cleanup_count=0,throw_count=0,caught_count=0,rethrow_count=0,exception_dtor=0;
struct Scope {
    int digit;
    ~Scope(){trace=trace*10+digit;++cleanup_count;}
};
struct Failure {
    int code;
    explicit Failure(int n):code(n){}
    ~Failure(){++exception_dtor;}
};
void leaf(int code) {
    Scope guard{2};++throw_count;throw Failure{code};
}
void middle(int code) {
    Scope guard{1};
    try{leaf(code);}catch(const Failure& e){
        ++caught_count;
        if(e.code!=code)abort();
        try{++throw_count;throw code+1;}
        catch(int n){++caught_count;if(n!=code+1)abort();trace=trace*10+5;}
        catch(...){abort();}
        if(e.code!=code)abort();
        trace=trace*10+3;++rethrow_count;throw;
    }
}
bool exception_unit() {
    for(int i=0;i<128;++i){
        trace=0;
        try{middle(i+10);return false;}
        catch(const Failure& e){
            ++caught_count;if(e.code!=i+10)return false;trace=trace*10+4;
        }catch(...){return false;}
        if(trace!=25314||exception_dtor!=i+1)return false;
    }
    return cleanup_count==256&&throw_count==256&&caught_count==384&&rethrow_count==128&&exception_dtor==128;
}
struct Left{virtual int left(){return 1;}};
struct Right{virtual int right(){return 2;}};
struct Derived:Left,Right{int right()override{return 17;}};
struct Other:Left{};
Right* cross(Left* x){return dynamic_cast<Right*>(x);}
Derived* down(Right* x){return dynamic_cast<Derived*>(x);}
Other* mismatch(Left* x){return dynamic_cast<Other*>(x);}
void* top(Right* x){return dynamic_cast<void*>(x);}
bool rtti_unit(){
    Derived d;Other o;Left* l=&d;Right* r=&d;
    if(static_cast<void*>(l)==static_cast<void*>(r))return false;
    return cross(l)==r&&down(r)==&d&&r->right()==17&&mismatch(l)==nullptr&&
        mismatch(&o)==&o&&cross(&o)==nullptr&&top(r)==static_cast<void*>(&d);
}
using Wide=unsigned __int128;
using SignedWide=__int128;
Wide udiv(Wide a,Wide b){return a/b;}
Wide umod(Wide a,Wide b){return a%b;}
SignedWide sdiv(SignedWide a,SignedWide b){return a/b;}
SignedWide smod(SignedWide a,SignedWide b){return a%b;}
double to_double(Wide a){return static_cast<double>(a);}
Wide from_double(double a){return static_cast<Wide>(a);}
bool helper_unit(){
    Wide d=(Wide(1)<<66)+15;Wide n=d*12345+123;
    SignedWide sd=static_cast<SignedWide>(d),sn=-static_cast<SignedWide>(n);
    Wide power=Wide(1)<<80;
    return udiv(n,d)==12345&&umod(n,d)==123&&sdiv(sn,sd)==-12345&&smod(sn,sd)==-123&&from_double(to_double(power))==power;
}
int tls_constructed=0,tls_destroyed=0,tls_value_after=0;
struct TlsGuard{
    int value;
    TlsGuard():value(13){++tls_constructed;}
    ~TlsGuard(){++tls_destroyed;tls_value_after=value;}
};
thread_local TlsGuard guard;
void check_shutdown(){
    if(tls_constructed!=1||tls_destroyed!=1||tls_value_after!=42)abort();
}
}
extern "C" {
constinit thread_local int native_init=17;
constinit thread_local int native_zero;
extern constinit thread_local int host_init;
extern constinit thread_local int host_zero;
int* host_native_address() noexcept;
int* host_local_address() noexcept;
int host_step() noexcept;
}
bool tls_unit(){
    if(native_init!=17||native_zero!=0||host_init!=7||host_zero!=0)return false;
    if(host_native_address()!=&native_init||host_local_address()!=&host_init)return false;
    if(&native_init==&native_zero||&host_init==&host_zero||&native_init==&host_init)return false;
    if(host_step()!=47)return false;
    if(native_init!=22||native_zero!=11||host_init!=9||host_zero!=5)return false;
    guard.value+=29;
    if(guard.value!=42||tls_constructed!=1||tls_destroyed!=0)return false;
    if(atexit(check_shutdown)!=0)return false;
    return true;
}
int main(){
    if(!allocation_unit())return 10;
    if(!exception_unit())return 11;
    if(!rtti_unit())return 12;
    if(!helper_unit())return 13;
    if(!tls_unit())return 14;
    return 42;
}
