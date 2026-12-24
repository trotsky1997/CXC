// SPDX-License-Identifier: Apache-2.0
#include "repl_type_display.hpp"

#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <type_traits>

namespace cxc::interpret {
namespace {

// Keep the display tied to native enum members. Some LowIR versions do not
// expose every scalar kind in the list.
#define CXC_DISPLAY_KIND(name, spelling) \
template<class T, class = void> struct kind_##name { \
    static bool matches(T) noexcept { return false; } \
}; \
template<class T> struct kind_##name<T, std::void_t<decltype(T::name)>> { \
    static bool matches(T value) noexcept { return value == T::name; } \
};

CXC_DISPLAY_KIND(Void, "void")
CXC_DISPLAY_KIND(Bool, "bool")
CXC_DISPLAY_KIND(I1, "i1")
CXC_DISPLAY_KIND(I8, "i8")
CXC_DISPLAY_KIND(I16, "i16")
CXC_DISPLAY_KIND(I32, "i32")
CXC_DISPLAY_KIND(I64, "i64")
CXC_DISPLAY_KIND(U8, "u8")
CXC_DISPLAY_KIND(U16, "u16")
CXC_DISPLAY_KIND(U32, "u32")
CXC_DISPLAY_KIND(U64, "u64")
CXC_DISPLAY_KIND(F32, "f32")
CXC_DISPLAY_KIND(F64, "f64")
CXC_DISPLAY_KIND(Ptr, "ptr")
CXC_DISPLAY_KIND(Pointer, "pointer")
CXC_DISPLAY_KIND(Ref, "ref")
CXC_DISPLAY_KIND(Reference, "reference")
CXC_DISPLAY_KIND(Address, "address")
#undef CXC_DISPLAY_KIND

const char* type_name(K type) noexcept {
#define CXC_DISPLAY_NAME(name, spelling) if (kind_##name<K>::matches(type)) return spelling;
    CXC_DISPLAY_NAME(Void, "void")
    CXC_DISPLAY_NAME(Bool, "bool")
    CXC_DISPLAY_NAME(I1, "i1")
    CXC_DISPLAY_NAME(I8, "i8")
    CXC_DISPLAY_NAME(I16, "i16")
    CXC_DISPLAY_NAME(I32, "i32")
    CXC_DISPLAY_NAME(I64, "i64")
    CXC_DISPLAY_NAME(U8, "u8")
    CXC_DISPLAY_NAME(U16, "u16")
    CXC_DISPLAY_NAME(U32, "u32")
    CXC_DISPLAY_NAME(U64, "u64")
    CXC_DISPLAY_NAME(F32, "f32")
    CXC_DISPLAY_NAME(F64, "f64")
    CXC_DISPLAY_NAME(Ptr, "ptr")
    CXC_DISPLAY_NAME(Pointer, "pointer")
    CXC_DISPLAY_NAME(Ref, "ref")
    CXC_DISPLAY_NAME(Reference, "reference")
    CXC_DISPLAY_NAME(Address, "address")
#undef CXC_DISPLAY_NAME
    return nullptr;
}

bool reference_kind(K type) noexcept {
    return kind_Ptr<K>::matches(type) || kind_Pointer<K>::matches(type) ||
           kind_Ref<K>::matches(type) || kind_Reference<K>::matches(type) ||
           kind_Address<K>::matches(type);
}

bool signed_kind(K type) noexcept {
    return kind_I8<K>::matches(type) || kind_I16<K>::matches(type) ||
           kind_I32<K>::matches(type) || kind_I64<K>::matches(type);
}

} // namespace

std::string format_repl_type(std::optional<K> type) {
    if (type) {
        if (const auto* name = type_name(*type)) return name;
    }
    return "<unavailable>";
}

std::string format_repl_binding_type(const ReplVariable& binding) {
    auto type = format_repl_type(binding.type);
    if (binding.reference_target) type += "&";
    if (binding.constant_expression) return "constexpr " + type;
    if (binding.read_only) return "const " + type;
    return type;
}

std::string format_repl_scalar(Scalar value) {
    if (kind_Void<K>::matches(value.kind)) return "void";
    if (kind_Bool<K>::matches(value.kind)) return truth(value) ? "true" : "false";
    std::ostringstream out;
    out.imbue(std::locale::classic());
    if (reference_kind(value.kind)) {
        out << "0x" << std::hex << value.bits;
    } else if (integer_kind(value.kind)) {
        if (signed_kind(value.kind)) out << signed_value(value);
        else out << (value.bits & integer_mask(value.kind));
    } else if (floating_kind(value.kind)) {
        const double number = float_value(value);
        if (std::isnan(number)) return "nan";
        if (std::isinf(number)) return std::signbit(number) ? "-inf" : "inf";
        out << std::setprecision(kind_F32<K>::matches(value.kind)
                                  ? std::numeric_limits<float>::max_digits10
                                  : std::numeric_limits<double>::max_digits10)
            << number;
    } else {
        return "<unavailable>";
    }
    return out.str();
}

std::string format_repl_signature(const ReplFunction& function) {
    std::string result = "fn " + function.name + "(";
    bool first = true;
    for (const auto& parameter : function.parameters) {
        if (!first) result += ", ";
        first = false;
        result += parameter.name + ": " + format_repl_type(parameter.type);
    }
    result += ") -> " + format_repl_type(function.result);
    return result;
}

} // namespace cxc::interpret
