// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    std::timed_mutex timed;
    std::unique_lock<std::timed_mutex> first(timed,std::chrono::milliseconds(0));
    if(!first.owns_lock())return 1;
    first.unlock();
    std::recursive_mutex recursive;
    recursive.lock();recursive.lock();
    if(!recursive.try_lock())return 2;
    recursive.unlock();recursive.unlock();recursive.unlock();
    std::recursive_timed_mutex repeated;
    repeated.lock();
    std::unique_lock<std::recursive_timed_mutex> nested(repeated,std::chrono::milliseconds(0));
    if(!nested.owns_lock())return 3;
    nested.unlock();repeated.unlock();
    int payload=0;
    timed.lock();
    std::thread worker([&]{std::lock_guard guard(timed);payload=42;});
    timed.unlock();worker.join();
    return payload==42?0:4;
}
