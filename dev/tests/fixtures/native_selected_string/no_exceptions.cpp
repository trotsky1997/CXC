// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <cstddef>
#include <memory>

int main(int argc, char**) {
    const auto impossible = static_cast<std::size_t>(-1);
    if (argc == 1) {
        std::wstring wide;
        wide.reserve(impossible);
    } else {
        std::allocator<unsigned> alloc;
        (void)alloc.allocate(impossible);
    }
    return 42;
}
