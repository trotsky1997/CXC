#include <cassert>
#include <cstdint>
#include <string_view>

#include "sema/editor_type_kind_name.hpp"

namespace {

struct KindName {
    sema::TypeKind kind;
    std::string_view name;
};

constexpr KindName cases[] = {
    {sema::TypeKind::Fundamental, "fundamental"},
    {sema::TypeKind::Class, "class"},
    {sema::TypeKind::Enum, "enum"},
    {sema::TypeKind::TemplateParameter, "template-parameter"},
    {sema::TypeKind::TemplateTemplateParameter, "template-template-parameter"},
    {sema::TypeKind::Pointer, "pointer"},
    {sema::TypeKind::LValueReference, "lvalue-reference"},
    {sema::TypeKind::RValueReference, "rvalue-reference"},
    {sema::TypeKind::MemberPointer, "member-pointer"},
    {sema::TypeKind::Array, "array"},
    {sema::TypeKind::Function, "function"},
    {sema::TypeKind::Value, "value"},
    {sema::TypeKind::Pack, "pack"},
    {sema::TypeKind::Expansion, "expansion"},
    {sema::TypeKind::Template, "template"},
    {sema::TypeKind::BoundPack, "bound-pack"},
    {sema::TypeKind::Vector, "vector"},
    {sema::TypeKind::Complex, "complex"},
    {sema::TypeKind::BlockPointer, "block-pointer"},
    {sema::TypeKind::Mode, "mode"},
    {sema::TypeKind::BitInt, "bit-int"},
};

constexpr bool names_match()
{
    for (const auto& entry : cases) {
        if (sema::editor_type_kind_name(entry.kind) != entry.name)
            return false;
    }
    return true;
}

static_assert(names_match(), "Type kind names must be usable at compile time");
static_assert(sema::editor_type_kind_name(static_cast<sema::TypeKind>(255)) == "unknown",
              "Out-of-range type kinds must return unknown");

} // namespace

int main()
{
    for (const auto& entry : cases)
        assert(sema::editor_type_kind_name(entry.kind) == entry.name);

    for (unsigned value = static_cast<unsigned>(sema::TypeKind::BitInt) + 1;
         value <= 255; ++value) {
        const auto kind = static_cast<sema::TypeKind>(static_cast<uint8_t>(value));
        assert(sema::editor_type_kind_name(kind) == "unknown");
    }
}
