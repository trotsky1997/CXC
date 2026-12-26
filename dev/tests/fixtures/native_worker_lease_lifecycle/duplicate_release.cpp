#include <cx/native_worker_lease_abi.hpp>
using cx::native::thread_abi::WorkerLease;
int main(){
    WorkerLease a{},b{};
    if(__cppgm_worker_reserve(&a)!=1||__cppgm_worker_reserve(&b)!=1)return 2;
    __cppgm_worker_release(&a);
    if(a.state!=2||b.state!=1)return 3;
    __cppgm_worker_release(&a);
    return 1;
}
