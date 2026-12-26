// SPDX-License-Identifier: Apache-2.0
#include <cx/copyable_enum_callback.hpp>
enum class Event : std::uint8_t { value };
struct Record {};
struct MutableOnly { bool operator()(int,Event,Record&) noexcept { return true; } };
int main() {
    MutableOnly value{};
    cx::rt::copyable_enum_callback<Event,Record> callback;
    return callback.emplace(cx::rt::move(value)) ? 42 : 1;
}
