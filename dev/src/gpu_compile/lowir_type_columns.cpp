#include "lowir_type_columns.hpp"

namespace cxc::gpu_compile {

LowIrIntegerTypeQuery query_lowir_integer_type(lowir::TypeKind kind) noexcept
{
    using lowir::TypeKind;
    switch (kind) {
    case TypeKind::I8:  return {true, {LowIrIntegerSign::signed_integer, 8}};
    case TypeKind::U8:  return {true, {LowIrIntegerSign::unsigned_integer, 8}};
    case TypeKind::I16: return {true, {LowIrIntegerSign::signed_integer, 16}};
    case TypeKind::U16: return {true, {LowIrIntegerSign::unsigned_integer, 16}};
    case TypeKind::I32: return {true, {LowIrIntegerSign::signed_integer, 32}};
    case TypeKind::U32: return {true, {LowIrIntegerSign::unsigned_integer, 32}};
    case TypeKind::I64: return {true, {LowIrIntegerSign::signed_integer, 64}};
    default: return {};
    }
}

void LowIrTypeColumns::append(const LowIrTypeRecord& r)
{
    kind_.push_back(r.kind);
    byte_width_.push_back(r.byte_width);
    byte_alignment_.push_back(r.byte_alignment);
    object_span_.push_back(r.object_span);
    source_.push_back(r.source);
    index_.push_back(r.index);
    definition_.push_back(r.definition);
}

} // namespace cxc::gpu_compile
