extern "C" void __cppgm_finish_process() noexcept;
extern "C" int atexit(void(*)());
static void forbidden(){__builtin_trap();}
int main(){if(atexit(forbidden))return 2;__cppgm_finish_process();return 1;}
