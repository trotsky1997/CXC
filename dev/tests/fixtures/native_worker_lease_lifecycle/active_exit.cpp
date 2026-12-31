#include <cx/native_worker_lease_abi.hpp>
using cx::native::thread_abi::WorkerLease;
extern "C" int atexit(void(*)());
static void forbidden(){__builtin_trap();}
int main(){WorkerLease active{};if(__cppgm_worker_reserve(&active)!=1||atexit(forbidden))return 2;return 42;}
