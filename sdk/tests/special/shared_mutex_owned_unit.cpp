// SPDX-License-Identifier: Apache-2.0
#include <shared_mutex>
#include <mutex>
#include <semaphore>
#include <thread>
#include <atomic>
#include <chrono>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
static bool shared_ownership(){
    std::shared_mutex mutex;
    std::binary_semaphore entered(0),leave(0);
    std::shared_lock main_reader(mutex);
    std::thread other_reader([&]{std::shared_lock lock(mutex);entered.release();leave.acquire();});
    entered.acquire();
    bool blocked=false;
    std::thread writer([&]{bool locked=mutex.try_lock();blocked=!locked;if(locked)mutex.unlock();});
    writer.join();
    leave.release();other_reader.join();main_reader.unlock();
    if(!blocked)return false;
    std::unique_lock exclusive(mutex);
    bool reader_blocked=false;
    std::thread reader([&]{bool locked=mutex.try_lock_shared();reader_blocked=!locked;if(locked)mutex.unlock_shared();});
    reader.join();exclusive.unlock();
    std::shared_mutex other;
    std::shared_lock first(mutex,std::defer_lock);
    if(first.owns_lock() || first.mutex()!=&mutex || !first.try_lock())return false;
    auto second=std::move(first);
    if(first.mutex() || !second.owns_lock())return false;
    auto* released=second.release();
    if(second.mutex() || !released)return false;
    released->unlock_shared();
    std::shared_lock a(mutex),b(other);
    a=std::move(b);
    if(a.mutex()!=&other || b.mutex())return false;
    const bool old_released=mutex.try_lock();
    if(old_released)mutex.unlock();
    a.unlock();
    return reader_blocked && old_released;
}
static bool timed_raii(){
    std::shared_timed_mutex mutex;
    std::binary_semaphore attempted(0),proceed(0);
    std::unique_lock main_writer(mutex);
    bool result=false;
    std::thread worker([&]{
        std::shared_lock reader(mutex,0ms);
        std::unique_lock writer(mutex,0ms);
        bool ok=!reader.owns_lock() && !writer.owns_lock() && reader.mutex()==&mutex && writer.mutex()==&mutex;
        ok=ok && !reader.try_lock_until(std::chrono::steady_clock::now()-1ns);
        attempted.release();proceed.acquire();
        ok=ok && writer.try_lock_for(1s);
        if(writer.owns_lock())writer.unlock();
        ok=ok && reader.try_lock_until(std::chrono::steady_clock::now()+1s);
        if(reader.owns_lock())reader.unlock();
        result=ok;
    });
    attempted.acquire();main_writer.unlock();proceed.release();worker.join();
    return result;
}
static bool timed_writer_reopens_readers(){
    std::shared_timed_mutex mutex;
    std::shared_lock held(mutex);
    std::binary_semaphore writer_started(0),admission_closed(0),reader_entered(0);
    std::atomic<bool> writer_finished=false;
    bool writer_timed_out=false;
    std::thread writer([&]{
        writer_started.release();
        const bool locked=mutex.try_lock_for(250ms);
        writer_timed_out=!locked;if(locked)mutex.unlock();
        writer_finished.store(true,std::memory_order_release);
    });
    writer_started.acquire();
    std::thread probe([&]{
        while(!writer_finished.load(std::memory_order_acquire)){
            if(!mutex.try_lock_shared()){admission_closed.release();return;}
            mutex.unlock_shared();std::this_thread::yield();
        }
    });
    const bool closed=admission_closed.try_acquire_for(1s);
    std::thread reader([&]{std::shared_lock lock(mutex,2s);if(lock.owns_lock())reader_entered.release();});
    writer.join();probe.join();
    // The original reader remains active. Timeout cleanup must nevertheless
    // admit and wake the new reader; cleanup below prevents a hung failure.
    const bool reopened=reader_entered.try_acquire_for(1s);
    held.unlock();reader.join();
    return closed && writer_timed_out && reopened;
}
int main(){
    expect(shared_ownership());
    expect(timed_raii());
    expect(timed_writer_reopens_readers());
    return finish();
}
