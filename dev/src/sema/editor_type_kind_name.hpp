#pragma once

#include <string_view>

#include "sema/semantic_types.h"

namespace sema {

constexpr std::string_view editor_type_kind_name(TypeKind kind) noexcept
{
    switch (kind) {
    case TypeKind::Fundamental: return "fundamental";
    case TypeKind::Class: return "class";
    case TypeKind::Enum: return "enum";
    case TypeKind::TemplateParameter: return "template-parameter";
    case TypeKind::TemplateTemplateParameter: return "template-template-parameter";
    case TypeKind::Pointer: return "pointer";
    case TypeKind::LValueReference: return "lvalue-reference";
    case TypeKind::RValueReference: return "rvalue-reference";
    case TypeKind::MemberPointer: return "member-pointer";
    case TypeKind::Array: return "array";
    case TypeKind::Function: return "function";
    case TypeKind::Value: return "value";
    case TypeKind::Pack: return "pack";
    case TypeKind::Expansion: return "expansion";
    case TypeKind::Template: return "template";
    case TypeKind::BoundPack: return "bound-pack";
    case TypeKind::Vector: return "vector";
    case TypeKind::Complex: return "complex";
    case TypeKind::BlockPointer: return "block-pointer";
    case TypeKind::Mode: return "mode";
    case TypeKind::BitInt: return "bit-int";
    }
    return "unknown";
}

} // namespace sema
