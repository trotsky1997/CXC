// SPDX-License-Identifier: Apache-2.0
// Same shared-ownership example as the freestanding runtime guide.
#include <barrier>
#include <latch>
#include <memory>
#include <thread>

struct Batch {
    std::latch ready{1};
    std::barrier<> stage{2};
    int value = 0;
};

int main() {
    auto batch = std::make_shared<Batch>();
    std::thread worker([batch] {
        batch->value = 21;
        batch->ready.count_down();
        batch->stage.arrive_and_wait();
        batch->value *= 2;
        batch->stage.arrive_and_drop();
    });
    batch->ready.wait();
    bool ok = batch->value == 21;
    batch->stage.arrive_and_wait();
    batch->stage.arrive_and_wait();
    ok = ok && batch->value == 42;
    worker.join();
    return ok ? 0 : 1;
}
