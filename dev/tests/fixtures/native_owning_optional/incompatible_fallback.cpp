// SPDX-License-Identifier: Apache-2.0
#include <optional>
struct Explicit { explicit operator int() const noexcept {return 42;} };
int main(){std::optional<int> value;return value.value_or(Explicit{});}
