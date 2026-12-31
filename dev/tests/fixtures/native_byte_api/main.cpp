// SPDX-License-Identifier: Apache-2.0
#include "types/fundamental_type.h"

namespace {
using F = FundamentalType;
using T = target_model::Target;

bool same(const char* a, const char* b)
{
    if (!a) return false;
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

struct Entry {
    F type;
    const char* spelling;
    unsigned size;
    unsigned rank;
    F canonical;
};

constexpr Entry values[] = {
    {F::SignedChar, "signed char", 1, 0, F::SignedChar},
    {F::ShortInt, "short int", 2, 0, F::ShortInt},
    {F::Int, "int", 4, 0, F::Int},
    {F::LongInt, "long int", 8, 0, F::LongInt},
    {F::LongLongInt, "long long int", 8, 0, F::LongLongInt},
    {F::UnsignedChar, "unsigned char", 1, 0, F::UnsignedChar},
    {F::UnsignedShortInt, "unsigned short int", 2, 0, F::UnsignedShortInt},
    {F::UnsignedInt, "unsigned int", 4, 0, F::UnsignedInt},
    {F::UnsignedLongInt, "unsigned long int", 8, 0, F::UnsignedLongInt},
    {F::UnsignedLongLongInt, "unsigned long long int", 8, 0, F::UnsignedLongLongInt},
    {F::WcharT, "wchar_t", 4, 0, F::WcharT},
    {F::Char, "char", 1, 0, F::Char},
    {F::Char8T, "char8_t", 1, 0, F::Char8T},
    {F::Char16T, "char16_t", 2, 0, F::Char16T},
    {F::Char32T, "char32_t", 4, 0, F::Char32T},
    {F::Bool, "bool", 1, 0, F::Bool},
    {F::Float, "float", 4, 3, F::Float},
    {F::Double, "double", 8, 4, F::Double},
    {F::LongDouble, "long double", 16, 5, F::LongDouble},
    {F::Void, "void", 0, 0, F::Void},
    {F::NullptrT, "nullptr_t", 8, 0, F::NullptrT},
    {F::Int128, "__int128", 16, 0, F::Int128},
    {F::UnsignedInt128, "unsigned __int128", 16, 0, F::UnsignedInt128},
    {F::Float16, "_Float16", 2, 2, F::Float16},
    {F::Float32, "_Float32", 4, 3, F::Float},
    {F::Float64, "_Float64", 8, 4, F::Double},
    {F::Float128, "_Float128", 16, 6, F::Float128},
    {F::Float32x, "_Float32x", 8, 4, F::Double},
    {F::Float64x, "_Float64x", 16, 5, F::LongDouble},
    {F::GnuFloat128, "__float128", 16, 6, F::Float128},
    {F::BFloat16, "__bf16", 2, 1, F::BFloat16},
    {F::StorageHalf, "__fp16", 2, 2, F::Float16},
    {static_cast<F>(255), "?", 0, 0, static_cast<F>(255)}
};

struct Layout {
    T target;
    unsigned word;
    unsigned extended;
    F representation;
};

constexpr Layout layouts[] = {
    {T::Linux, 8, 16, F::LongDouble},
    {T::MacOS, 8, 16, F::LongDouble},
    {T::I386Linux, 4, 12, F::LongDouble},
    {T::AArch64MacOS, 8, 8, F::Double},
    {T::AArch64Linux, 8, 16, F::Float128},
    {T::Wasm32, 4, 16, F::Float128},
    {T::Wasi, 4, 16, F::Float128},
    {T::Wasm64, 8, 16, F::Float128},
    {T::Emscripten, 4, 16, F::Float128}
};
} // namespace

int main()
{
    for (const auto& item : values) {
        const auto t = item.type;
        if (!same(FundamentalTypeName(t), item.spelling)) return 1;
        if (FundamentalTypeSize(t) != item.size) return 2;
        if (FloatingRank(t) != item.rank || IsFloatingFundamental(t) != bool(item.rank)) return 3;
        if (FloatingRepresentation(t) != item.canonical) return 4;
        for (const auto& layout : layouts) {
            const bool wide = item.canonical == F::LongDouble;
            const bool word = t == F::NullptrT || t == F::LongInt || t == F::UnsignedLongInt;
            const unsigned bytes = wide ? layout.extended : word ? layout.word : item.size;
            if (FundamentalTypeSize(t, layout.target) != bytes) return 5;
            if (FloatingRepresentation(t, layout.target) != (wide ? layout.representation : item.canonical)) return 6;
        }
    }
    return 42;
}
