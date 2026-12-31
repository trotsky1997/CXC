// SPDX-License-Identifier: Apache-2.0
#include <cx/copyable_enum_callback.hpp>
enum class Event : std::uint8_t { value };
struct Record {};
struct BadCopy {
    BadCopy() noexcept {}
    BadCopy(const BadCopy&) noexcept(false) {}
    BadCopy(BadCopy&&) noexcept {}
    bool operator()(int,Event,Record&) const noexcept { return true; }
};
int main() {
    BadCopy value{};
    cx::rt::copyable_enum_callback<Event,Record> callback;
    return callback.emplace(cx::rt::move(value)) ? 42 : 1;
}
