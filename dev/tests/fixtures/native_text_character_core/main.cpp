// SPDX-License-Identifier: Apache-2.0
#include <cx/char_traits_core.hpp>
#include <cx/text_hash_core.hpp>
#include <cx/type_traits_core.hpp>

using Traits = cx::rt::char_traits_core;
using cx::rt::char_text_hash;
using cx::rt::text_key_fold;
static_assert(cx::rt::is_same<Traits::char_type,char>::value);
static_assert(cx::rt::is_same<Traits::int_type,int>::value);
static_assert(Traits::eq('A','A') && !Traits::eq('A','B'));
static_assert(Traits::lt(static_cast<char>(0x7f),static_cast<char>(0x80)));
static_assert(Traits::to_int_type(static_cast<char>(255)) == 255);
static_assert(Traits::eof() == -1 && Traits::not_eof(-1) == 0);

int main() {
    char data[6] = {'A','\0',static_cast<char>(0x80),static_cast<char>(0xff),'B','\0'};
    if (Traits::length(data) != 1 || Traits::length(data + 5) != 0) return 1;
    if (Traits::find(data,5,'\0') != data + 1 ||
        Traits::find(data,5,static_cast<char>(0xff)) != data + 3 ||
        Traits::find(data,5,'Z') != nullptr || Traits::find(nullptr,0,'A') != nullptr) return 2;
    char lower[2] = {static_cast<char>(0x7f),'X'};
    char higher[2] = {static_cast<char>(0x80),'X'};
    if (Traits::compare(lower,higher,2) >= 0 || Traits::compare(higher,lower,2) <= 0 ||
        Traits::compare(data,data,5) != 0 || Traits::compare(nullptr,nullptr,0) != 0) return 3;

    char target[7] = {'!','!','!','!','!','!','!'};
    if (Traits::copy(target + 1,data,5) != target + 1 ||
        Traits::compare(target + 1,data,5) != 0 || target[0] != '!' || target[6] != '!') return 4;
    if (Traits::copy(nullptr,nullptr,0) != nullptr) return 5;
    char overlap[8] = {'a','b','c','d','e','f','X','Y'};
    if (Traits::move(overlap + 2,overlap,4) != overlap + 2 ||
        overlap[0] != 'a' || overlap[1] != 'b' || overlap[2] != 'a' ||
        overlap[3] != 'b' || overlap[4] != 'c' || overlap[5] != 'd' ||
        overlap[6] != 'X' || overlap[7] != 'Y') return 6;
    if (Traits::move(overlap,overlap + 2,4) != overlap ||
        overlap[0] != 'a' || overlap[1] != 'b' || overlap[2] != 'c' ||
        overlap[3] != 'd' || overlap[4] != 'c' || overlap[5] != 'd' ||
        overlap[6] != 'X' || overlap[7] != 'Y') return 7;
    if (Traits::move(nullptr,nullptr,0) != nullptr) return 8;

    if (Traits::assign(target + 2,3,static_cast<char>(0xfe)) != target + 2 ||
        Traits::to_int_type(target[2]) != 254 || Traits::to_int_type(target[3]) != 254 ||
        Traits::to_int_type(target[4]) != 254 || target[1] != 'A' ||
        target[5] != 'B' || target[6] != '!') return 9;
    if (Traits::assign(nullptr,0,'?') != nullptr) return 10;
    Traits::assign(target[0],'Q');
    if (target[0] != 'Q' || !Traits::eq_int_type(Traits::to_int_type(static_cast<char>(0xff)),255) ||
        Traits::to_char_type(255) != static_cast<char>(0xff) ||
        Traits::eq_int_type(Traits::eof(),255) || Traits::not_eof(255) != 255) return 11;

    // The actual existing multiply-131 fold consumes the explicitly
    // selected code units, including interior NUL and negative char bits.
    if (char_text_hash(data,5) != 19144724944UL ||
        char_text_hash(data,1) != 65UL || char_text_hash(data,2) != 8515UL ||
        char_text_hash(nullptr,0) != 0) return 12;
    if (char_text_hash(target,0) != 0 ||
        text_key_fold<char,unsigned char>(data,5) != char_text_hash(data,5)) return 13;
    unsigned short wider[3] = {1u,256u,65535u};
    if (text_key_fold<unsigned short,unsigned short>(wider,3) != 116232UL) return 14;

    char all[256];
    for (unsigned i = 0;i < 256u;++i) all[i] = static_cast<char>(i);
    if (char_text_hash(all,256) != 766586828855917696UL) return 15;
    // Actual byte hash equality for separate equal sequences, no locale
    // or NUL dependence. Different lengths are not treated as equality.
    char same[5];
    Traits::copy(same,data,5);
    if (Traits::compare(same,data,5) != 0 ||
        char_text_hash(same,5) != char_text_hash(data,5)) return 16;
    return 42;
}
