extern "C" void __cppgm_finish_thread() noexcept;
int main(){try {throw 7;} catch(int){__cppgm_finish_thread();return 1;}}
