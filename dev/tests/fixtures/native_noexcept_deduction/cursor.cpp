// SPDX-License-Identifier: Apache-2.0
#include <cx/core/byte_cursor.hpp>
int main() {
    const std::byte input[3]={std::byte{42},std::byte{0x12},std::byte{0x34}};
    cx::ByteCursor cursor{cx::Bytes(input,3)};
    auto tag=cursor.read_u8();
    auto invalid=cursor.read_u32_le();
    if (!tag || *tag!=42 || invalid || invalid.error().byte_offset()!=1 || cursor.position()!=1) return 1;
    auto field=cursor.read_u16_be();
    return field && *field==0x1234 && cursor.empty() ? 42 : 2;
}
