extern "C" void __cxa_guard_release(unsigned long long*);
int main(){alignas(8) unsigned long long guard=0;__cxa_guard_release(&guard);return 1;}
