// SPDX-License-Identifier: Apache-2.0
#include <vector>
struct ThrowMove {
    ThrowMove() noexcept=default;
    ThrowMove(const ThrowMove&)=default;
    ThrowMove(ThrowMove&&) noexcept(false) {}
    ~ThrowMove()noexcept=default;
};
int main(){std::vector<ThrowMove> rejected;return 1;}
