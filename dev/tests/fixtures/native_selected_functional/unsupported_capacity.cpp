// SPDX-License-Identifier: Apache-2.0
#include <functional>
enum class Event : std::uint8_t { value };
struct Context {};
struct Target {
    char bytes[65];
    bool operator()(int,Event,Context&) const noexcept {return true;}
};
int main(){Target target{};std::function<bool(int,Event,Context&)> other=target;return 1;}
