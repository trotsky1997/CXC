// SPDX-License-Identifier: Apache-2.0
#include <functional>
enum class Event : std::uint8_t { value };
struct Context {};
struct Target {
    Target() noexcept {}
    Target(const Target&) noexcept(false) {}
    Target(Target&&) noexcept {}
    bool operator()(int,Event,Context&) const {return true;}
};
int main(){Target target{};std::function<bool(int,Event,Context&)> other=target;return 1;}
