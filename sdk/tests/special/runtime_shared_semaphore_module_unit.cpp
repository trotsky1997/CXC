// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    using namespace std::chrono_literals;
    std::shared_timed_mutex mutex;
    std::binary_semaphore attempted(0),proceed(0);
    std::unique_lock held(mutex);
    int value=7;
    bool success=false;
    std::thread worker([&]{
        std::unique_lock exclusive(mutex,0ms);
        const bool blocked=!exclusive.owns_lock();
        attempted.release();proceed.acquire();
        std::shared_lock shared(mutex,1s);
        success=blocked && shared.owns_lock() && value==7;
    });
    attempted.acquire();held.unlock();proceed.release();worker.join();
    std::counting_semaphore<2> count(0);
    count.release(0);
    return success && !count.try_acquire_for(0ms)?0:1;
}
