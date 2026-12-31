// SPDX-License-Identifier: Apache-2.0
#include <semaphore>
#include <thread>
#include <chrono>
int main(){
    using namespace std::chrono;
    std::counting_semaphore<3> slots(0);
    if(slots.try_acquire()||slots.try_acquire_for(milliseconds(0))||slots.try_acquire_until(steady_clock::now()+milliseconds(1)))return 1;
    int value=0;
    std::binary_semaphore ready(0);
    std::thread worker([&](){
        slots.acquire();
        value=42;
        ready.release();
    });
    slots.release(3);
    bool acquired=ready.try_acquire_for(seconds(2));
    worker.join();
    if(!acquired || !slots.try_acquire_for(seconds(2)) || !slots.try_acquire_for(seconds(2)))return 2;
    return slots.try_acquire()?3:value;
}
