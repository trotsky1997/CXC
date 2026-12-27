// Direct ordinary Native consumer of the actual preprocessor arithmetic TU.
#include "preprocess/expr/pp_arithmetic.h"

using Op = PPOperator;
static constexpr uint64_t hi = 1ull << 63;
static constexpr uint64_t max = hi - 1;
static constexpr uint64_t all = ~0ull;

static bool u(Op op, PPValue arg, bool ok, bool uns, uint64_t bits)
{
    PPValue result{123, !uns};
    bool actual = ApplyPPUnary(op, arg, result);
    return actual == ok && result.is_unsigned == uns &&
           (!ok || result.bits == bits);
}
static bool b(Op op, PPValue l, PPValue r, bool ok, bool uns, uint64_t bits)
{
    PPValue result{123, !uns};
    bool actual = ApplyPPBinary(op, l, r, result);
    return actual == ok && result.is_unsigned == uns &&
           (!ok || result.bits == bits);
}
int main()
{
    // Exact grammar table, not an alternative precedence implementation.
    if (PPOperatorPrecedence(Op::Plus)!=11 || PPOperatorPrecedence(Op::Minus)!=11 ||
        PPOperatorPrecedence(Op::LogicalNot)!=11 || PPOperatorPrecedence(Op::Complement)!=11 ||
        PPOperatorPrecedence(Op::Multiply)!=10 || PPOperatorPrecedence(Op::Divide)!=10 ||
        PPOperatorPrecedence(Op::Modulo)!=10 || PPOperatorPrecedence(Op::Add)!=9 ||
        PPOperatorPrecedence(Op::Subtract)!=9 || PPOperatorPrecedence(Op::ShiftLeft)!=8 ||
        PPOperatorPrecedence(Op::ShiftRight)!=8 || PPOperatorPrecedence(Op::Less)!=7 ||
        PPOperatorPrecedence(Op::Greater)!=7 || PPOperatorPrecedence(Op::LessEqual)!=7 ||
        PPOperatorPrecedence(Op::GreaterEqual)!=7 || PPOperatorPrecedence(Op::Equal)!=6 ||
        PPOperatorPrecedence(Op::NotEqual)!=6 || PPOperatorPrecedence(Op::BitAnd)!=5 ||
        PPOperatorPrecedence(Op::BitXor)!=4 || PPOperatorPrecedence(Op::BitOr)!=3 ||
        PPOperatorPrecedence(Op::LogicalAnd)!=2 || PPOperatorPrecedence(Op::LogicalOr)!=1)
        return 1;
    if (!u(Op::Plus,{all,true},true,true,all) ||
        !u(Op::Minus,{7,false},true,false,all-6) ||
        !u(Op::Minus,{hi,false},false,false,0) ||
        !u(Op::Minus,{hi,true},true,true,hi) ||
        !u(Op::LogicalNot,{0,true},true,false,1) ||
        !u(Op::LogicalNot,{1,false},true,false,0) ||
        !u(Op::Complement,{0,false},true,false,all))
        return 2;
    if (!b(Op::Add,{max,false},{1,false},false,false,0) ||
        !b(Op::Add,{all,true},{1,false},true,true,0) ||
        !b(Op::Add,{all,false},{1,false},true,false,0) ||
        !b(Op::Subtract,{hi,false},{1,false},false,false,0) ||
        !b(Op::Subtract,{0,true},{1,false},true,true,all) ||
        !b(Op::Multiply,{hi,false},{all,false},false,false,0) ||
        !b(Op::Multiply,{2,false},{max,false},false,false,0) ||
        !b(Op::Multiply,{hi,false},{1,false},true,false,hi) ||
        !b(Op::Multiply,{hi,true},{2,false},true,true,0))
        return 3;
    // Boundaries from the existing phase-4 pp_integer_representation fixture.
    if (!b(Op::Divide,{all-6,false},{3,false},true,false,all-1) ||
        !b(Op::Modulo,{all-6,false},{3,false},true,false,all) ||
        !b(Op::Divide,{hi,false},{all,false},false,false,0) ||
        !b(Op::Modulo,{hi,false},{all,false},false,false,0) ||
        !b(Op::Divide,{1,false},{0,false},false,false,0) ||
        !b(Op::Modulo,{1,true},{0,false},false,true,0) ||
        !b(Op::Divide,{all,true},{2,false},true,true,max) ||
        !b(Op::Modulo,{all,true},{2,false},true,true,1))
        return 4;
    if (!b(Op::ShiftRight,{all,false},{63,false},true,false,all) ||
        !b(Op::ShiftRight,{hi,true},{63,false},true,true,1) ||
        !b(Op::ShiftLeft,{1,false},{63,true},true,false,hi) ||
        !b(Op::ShiftLeft,{hi,true},{1,false},true,true,0) ||
        !b(Op::ShiftLeft,{1,false},{all,false},false,false,0) ||
        !b(Op::ShiftRight,{1,true},{64,true},false,true,0))
        return 5;
    if (!b(Op::Less,{all,false},{0x80000000,false},true,false,1) ||
        !b(Op::Less,{all,false},{0x80000000,true},true,false,0) ||
        !b(Op::Greater,{2,false},{1,false},true,false,1) ||
        !b(Op::LessEqual,{all,false},{all,true},true,false,1) ||
        !b(Op::GreaterEqual,{0,false},{all,false},true,false,1) ||
        !b(Op::Equal,{all,false},{all,true},true,false,1) ||
        !b(Op::NotEqual,{1,false},{2,true},true,false,1) ||
        !b(Op::BitAnd,{6,false},{3,true},true,true,2) ||
        !b(Op::BitXor,{6,false},{3,false},true,false,5) ||
        !b(Op::BitOr,{6,true},{3,false},true,true,7) ||
        !b(Op::LogicalAnd,{1,false},{0,true},true,false,0) ||
        !b(Op::LogicalOr,{0,false},{1,true},true,false,1))
        return 6;
    return 42;
}
