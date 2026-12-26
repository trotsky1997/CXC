extern "C" int __cxa_guard_acquire(unsigned long long*);
int main(){alignas(8) unsigned long long guard=0;if(__cxa_guard_acquire(&guard)!=1)return 2;__cxa_guard_acquire(&guard);return 1;}
