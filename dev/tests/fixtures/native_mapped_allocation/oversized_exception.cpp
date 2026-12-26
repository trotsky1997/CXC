using usize=__SIZE_TYPE__;
extern "C" void* __cxa_allocate_exception(usize);
int main(){__cxa_allocate_exception(static_cast<usize>(-1));return 1;}
