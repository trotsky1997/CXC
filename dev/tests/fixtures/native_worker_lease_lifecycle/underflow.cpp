#include <cx/native_worker_lease_abi.hpp>
using cx::native::thread_abi::WorkerLease;
int main(){WorkerLease forged{1};__cppgm_worker_release(&forged);return 1;}
