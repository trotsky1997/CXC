// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    std::stop_source source;
    auto token=source.get_token();
    int callbacks=0;
    std::stop_callback callback(token,[&]()noexcept{++callbacks;});
    if(!source.request_stop() || !token.stop_requested() || callbacks!=1)return 1;
    std::condition_variable_any changed;
    std::mutex mutex;
    std::binary_semaphore entered(0);
    bool completed=true;
    {
        std::jthread worker([&](std::stop_token stop){
            std::unique_lock<std::mutex> lock(mutex);entered.release();
            completed=changed.wait(lock,stop,[]{return false;});
        });
        entered.acquire();
    }
    if(completed)return 2;
    std::jthread empty;
    return !empty.joinable() && !empty.get_stop_source().stop_possible()?0:3;
}
