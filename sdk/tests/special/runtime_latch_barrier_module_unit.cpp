// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    std::latch ready(1);
    int payload=0,completed=0;
    std::barrier stage(2,[&]()noexcept{++completed;});
    std::thread worker([&]{
        payload=21;ready.count_down();
        stage.arrive_and_wait();
        payload*=2;stage.arrive_and_drop();
    });
    ready.wait();
    if(payload!=21)return 1;
    stage.arrive_and_wait();
    auto arrival=stage.arrive();
    stage.wait(std::move(arrival));
    worker.join();
    if(payload!=42 || completed!=2)return 2;
    std::latch wide(std::latch::max());
    wide.count_down(std::latch::max());
    if(!wide.try_wait())return 3;
    return 0;
}
