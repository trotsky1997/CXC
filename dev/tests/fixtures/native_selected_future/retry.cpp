// SPDX-License-Identifier: Apache-2.0

#include <future>
#include <stdexcept>
#include <utility>

struct CopyBomb {
    static inline bool throw_on_copy = true;
    CopyBomb() = default;
    CopyBomb(const CopyBomb&) {
        if (throw_on_copy) throw std::runtime_error("copy failed");
    }
    CopyBomb(CopyBomb&&) noexcept = default;
};

int main() {
    std::promise<CopyBomb> promise;
    auto future = promise.get_future();
    CopyBomb value;

    try {
        promise.set_value(value);
        return 1;
    } catch (const std::runtime_error&) {
    } catch (...) {
        return 2;
    }

    try {
        if (future.wait_for(std::chrono::seconds(0)) != std::future_status::timeout)
            return 3;
    } catch (...) {
        return 4;
    }

    CopyBomb::throw_on_copy = false;
    try {
        promise.set_value(value);
    } catch (...) {
        return 5;
    }

    try {
        future.get();
    } catch (...) {
        return 6;
    }
    return 42;
}
