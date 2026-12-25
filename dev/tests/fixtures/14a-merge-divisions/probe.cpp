// SPDX-License-Identifier: Apache-2.0
extern "C" int merged_signed(int x) {return (x/3)/5;}
extern "C" unsigned merged_unsigned(unsigned x) {return (x/3u)/5u;}
extern "C" unsigned merged_shift(unsigned x) {return (x>>3)/7u;}
extern "C" int sign_limit_control(int x) {return (x/32768)/65536;}
extern "C" unsigned width_limit_control(unsigned x) {return (x/65536u)/65536u;}
extern "C" int negative_divisor_control(int x) {return (x/-3)/5;}
