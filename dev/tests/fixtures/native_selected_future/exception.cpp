// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <thread>
#include <exception>

int main() {
    std::promise<int> promise;
    auto future = promise.get_future();

    std::thread worker([promise = std::move(promise)]() mutable {
        try {
            throw 17;
        } catch (...) {
            promise.set_exception(std::current_exception());
        }
    });

    worker.join();

    try {
        (void)future.get();
        return 1;
    } catch (int value) {
        return value == 17 ? 42 : 2;
    } catch (...) {
        return 3;
    }
}
