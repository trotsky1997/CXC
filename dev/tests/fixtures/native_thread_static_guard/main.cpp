// SPDX-License-Identifier: Apache-2.0
extern "C" int __cxa_guard_acquire(unsigned long long*);
extern "C" void __cxa_guard_release(unsigned long long*);
extern "C" void __cxa_guard_abort(unsigned long long*);
static int attempts;
static int initializer(){++attempts;if(attempts==1)throw 7;return 42;}
static int real_local(){static int value=initializer();return value;}
int main(){
    alignas(8) unsigned long long guard=0;
    if(__cxa_guard_acquire(&guard)!=1 || (guard&0xffffffffull)!=0x100 || !(guard>>32))return 1;
    __cxa_guard_abort(&guard);if(guard!=0)return 2;
    if(__cxa_guard_acquire(&guard)!=1)return 3;
    __cxa_guard_release(&guard);if(guard!=1||__cxa_guard_acquire(&guard)!=0)return 4;
    try {real_local();return 5;} catch(int n){if(n!=7)return 6;}
    if(real_local()!=42||real_local()!=42||attempts!=2)return 7;
    return 42;
}
