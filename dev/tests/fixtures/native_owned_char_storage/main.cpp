// SPDX-License-Identifier: Apache-2.0
#include "../../../../sdk/runtime/include/cx/owned_char_storage.hpp"
#include <cx/native_output.hpp>

using cx::rt::owned_char_storage;
using cx::rt::char_traits_core;
using cx::rt::move;
using cx::rt::try_encode_base64;
using cx::rt::base64_encoded_size;
static_assert(sizeof(std::size_t) == 8);

int main() {
    const char raw[6] = {'f','o','o','\0',static_cast<char>(0xff),static_cast<char>(0x80)};
    owned_char_storage a(24);
    if (!a.valid() || !a.empty() || a.capacity() != 0 || !a.data() ||
        a.c_str()[0] != '\0' || a.limit() != 24) return 1;
    if (!a.try_reserve(8) || a.capacity() != 8 || !a.try_assign(raw,6) ||
        a.size() != 6 || a.c_str()[6] != '\0' ||
        char_traits_core::length(a.c_str()) != 3) return 2;

    // Growth from aliased source must leave the original alive until
    // both the existing and appended bytes have been copied.
    if (!a.try_append(a.data(),a.size()) || a.size() != 12 ||
        a.capacity() < 12 || a.c_str()[12] != '\0' ||
        char_traits_core::compare(a.data(),raw,6) ||
        char_traits_core::compare(a.data()+6,raw,6)) return 3;
    if (!a.try_reserve(20) || !a.try_append(a.data()+1,3) ||
        a.size() != 15 || a.capacity() != 20 ||
        a.data()[12] != 'o' || a.data()[13] != 'o' || a.data()[14] != '\0' ||
        a.data()[15] != '\0') return 4;

    const char slice[6] = {'o','\0',static_cast<char>(0xff),static_cast<char>(0x80),'f','o'};
    if (!a.try_assign(a.data()+2,6) || a.size() != 6 ||
        char_traits_core::compare(a.data(),slice,6) || a.c_str()[6] != '\0') return 5;
    if (!a.try_resize(9,'x') || a.size() != 9 ||
        a.data()[6] != 'x' || a.data()[7] != 'x' || a.data()[8] != 'x' ||
        !a.try_resize(4) || a.size() != 4 || a.data()[4] != '\0') return 6;
    if (!a.try_push_back('Z') || a.size() != 5 ||
        a.data()[4] != 'Z' || a.c_str()[5] != '\0') return 7;

    char extra[24] = {};
    const char preserved[5] = {'o','\0',static_cast<char>(0xff),static_cast<char>(0x80),'Z'};
    char* held = a.data();
    if (a.try_reserve(25) || a.try_append(extra,24) || a.try_assign(nullptr,1) ||
        a.data() != held || a.capacity() != 20 || a.size() != 5 ||
        char_traits_core::compare(a.data(),preserved,5) || a.c_str()[5] != '\0') return 8;
    if (!a.try_append(nullptr,0) || a.data() != held || a.size() != 5) return 9;

    owned_char_storage small(3);
    if (!small.try_assign("ok",2) || small.try_assign_from(a) ||
        small.size() != 2 || char_traits_core::compare(small.data(),"ok",2)) return 10;
    owned_char_storage copy(24);
    if (!copy.try_assign_from(a) || copy.size() != a.size() ||
        char_traits_core::compare(copy.data(),a.data(),a.size())) return 11;
    copy.data()[0] = 'Q';
    if (a.data()[0] != 'o' || copy.data()[0] != 'Q') return 12;
    owned_char_storage moved(move(copy));
    if (!copy.empty() || copy.capacity() != 0 || copy.c_str()[0] != '\0' ||
        moved.size() != 5 || moved.data()[0] != 'Q' ||
        !copy.try_push_back('R') || copy.data()[0] != 'R') return 13;
    small = move(moved);
    if (small.limit() != 24 || small.size() != 5 || small.data()[0] != 'Q' ||
        !moved.empty() || moved.c_str()[0] != '\0') return 14;
    const auto old_cap = small.capacity();
    small.clear();
    if (!small.empty() || small.capacity() != old_cap || small.c_str()[0] != '\0' ||
        !small.try_assign(nullptr,0)) return 15;

    owned_char_storage invalid(static_cast<std::size_t>(-1));
    if (invalid.valid() || invalid.try_reserve(0) || invalid.try_assign(nullptr,0) ||
        invalid.try_append(nullptr,0)) return 16;
    std::size_t encoded_size = 99;
    if (!base64_encoded_size(0,encoded_size) || encoded_size != 0 ||
        !base64_encoded_size(1,encoded_size) || encoded_size != 4 ||
        !base64_encoded_size(2,encoded_size) || encoded_size != 4 ||
        !base64_encoded_size(3,encoded_size) || encoded_size != 4 ||
        !base64_encoded_size(6,encoded_size) || encoded_size != 8 ||
        base64_encoded_size(static_cast<std::size_t>(-1),encoded_size) || encoded_size != 8) return 17;

    owned_char_storage encoded(8);
    if (!try_encode_base64(encoded,raw,6) || encoded.size() != 8 ||
        char_traits_core::compare(encoded.data(),"Zm9vAP+A",8) || encoded.c_str()[8] != '\0') return 18;
    owned_char_storage alias(8);
    if (!alias.try_assign(raw,6) || !try_encode_base64(alias,alias.data(),alias.size()) ||
        alias.size() != 8 || char_traits_core::compare(alias.data(),encoded.data(),8)) return 19;
    owned_char_storage short_output(7);
    if (!short_output.try_assign("keep",4)) return 20;
    char* previous = short_output.data();
    if (try_encode_base64(short_output,raw,6) || short_output.data() != previous ||
        short_output.size() != 4 || char_traits_core::compare(short_output.data(),"keep",4)) return 21;
    owned_char_storage tail(8);
    if (!try_encode_base64(tail,raw,1) || tail.size() != 4 ||
        char_traits_core::compare(tail.data(),"Zg==",4) ||
        !try_encode_base64(tail,raw,2) || tail.size() != 4 ||
        char_traits_core::compare(tail.data(),"Zm8=",4) ||
        !try_encode_base64(tail,nullptr,0) || !tail.empty() || tail.c_str()[0] != '\0') return 22;

    // Exercise a true allocation refusal, beyond the actual Native
    // allocator PTRDIFF_MAX guard. No enormous mmap is needed: the
    // provider itself must reject and preserve the previous owner.
    const std::size_t impossible = 9223372036854775808UL;
    owned_char_storage allocation_limit(impossible);
    if (!allocation_limit.try_assign("live",4)) return 25;
    char* allocation_previous = allocation_limit.data();
    const auto allocation_capacity = allocation_limit.capacity();
    if (allocation_limit.try_reserve(impossible) ||
        allocation_limit.data() != allocation_previous ||
        allocation_limit.capacity() != allocation_capacity ||
        allocation_limit.size() != 4 ||
        char_traits_core::compare(allocation_limit.data(),"live",4)) return 26;

    // Actual selected production OutputStream receives the owned
    // pointer and explicit size; the first record has an embedded NUL
    // and two non-ASCII bytes. This is not C-string output.
    owned_char_storage original(6);
    if (!original.try_assign(raw,6)) return 23;
    cx::native::OutputStream& stream = cx::native::standard_output();
    stream.write(original.data(),original.size()).write("\n",1)
          .write(encoded.data(),encoded.size()).flush();
    if (!stream.good()) return 24;
    return 42;
}
