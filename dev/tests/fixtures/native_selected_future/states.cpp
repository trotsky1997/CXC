// SPDX-License-Identifier: Apache-2.0
#include <chrono>
#include <future>
#include <utility>

int main() {
    std::future<void> abandoned;
    {
        std::promise<void> promise;
        abandoned = promise.get_future();
    }
    if (abandoned.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return 1;
    try {
        abandoned.get();
        return 2;
    } catch (const std::future_error& error) {
        if (error.code() != std::make_error_code(std::future_errc::broken_promise)) return 3;
    }
    if (abandoned.valid()) return 4;
    int value = 40;
    std::promise<int&> source;
    auto f = source.get_future();
    auto moved = std::move(f);
    if (f.valid() || !moved.valid()) return 5;
    try {
        (void)source.get_future();
        return 6;
    } catch (const std::future_error& error) {
        if (error.code() != std::make_error_code(std::future_errc::future_already_retrieved)) return 7;
    }
    source.set_value(value);
    try {
        source.set_value(value);
        return 8;
    } catch (const std::future_error& error) {
        if (error.code() != std::make_error_code(std::future_errc::promise_already_satisfied)) return 9;
    }
    if (moved.wait_until(std::chrono::steady_clock::now()) != std::future_status::ready) return 10;
    moved.get() += 2;
    return value;
}
