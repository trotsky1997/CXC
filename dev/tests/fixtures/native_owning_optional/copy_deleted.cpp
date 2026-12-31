// SPDX-License-Identifier: Apache-2.0
#include <optional>
struct Unique {
    Unique() = default;
    Unique(const Unique&) = delete;
    Unique(Unique&&) noexcept = default;
};
int main() {
    std::optional<Unique> a(std::in_place);
    std::optional<Unique> b(a);
    return b.has_value();
}
