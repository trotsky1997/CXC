// SPDX-License-Identifier: Apache-2.0
#include "sema/integral_arithmetic.h"
// This is the actual public integral-arithmetic data/type interface,
// with no unrelated diagnostic/graph dependencies.
int main() {
    const sema::IntegralKind signed32(32,true);
    const sema::IntegralKind boolean(1,false,true);
    const sema::IntegralKind bitprecise(17,true,false,true);
    const sema::Type* const absent=nullptr;
    const sema::Constant value{42,absent};
    const TokenKind op=TokenKind::OP_PLUS;
    if(signed32.bits!=32||!signed32.is_signed||signed32.is_bool||signed32.is_bit_precise)return 1;
    if(boolean.bits!=1||boolean.is_signed||!boolean.is_bool||boolean.is_bit_precise)return 2;
    if(bitprecise.bits!=17||!bitprecise.is_signed||bitprecise.is_bool||!bitprecise.is_bit_precise)return 3;
    if(value.bits!=42||value.type!=nullptr||op!=TokenKind::OP_PLUS)return 4;
    return 42;
}
