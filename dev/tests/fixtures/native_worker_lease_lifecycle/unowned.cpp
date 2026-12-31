#include <cx/native_worker_lease_abi.hpp>
using cx::native::thread_abi::WorkerLease;
int main(){WorkerLease empty{};__cppgm_worker_release(&empty);return 1;}
