#pragma once
#include "stages.hpp"
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// A lowered base identity is supplied by the caller. Zero denotes an unknown
// identity. Pointer qualifiers are stored from the innermost pointer outward.
enum class TypeQualifier : std::uint8_t {
    none = 0, const_qualified = 1, volatile_qualified = 2, const_volatile = 3
};
enum class ReferenceKind : std::uint8_t { none, lvalue, rvalue };
enum class QualifiedTypeForm : std::uint8_t { flattened, complex };

struct QualifiedType {
    std::uint64_t base = 0;
    TypeQualifier base_qualifiers = TypeQualifier::none;
    std::vector<TypeQualifier> pointer_qualifiers;
    ReferenceKind reference = ReferenceKind::none;
    QualifiedTypeForm form = QualifiedTypeForm::flattened;
};

enum class QualifiedQueryKind : std::uint8_t {
    type_equality,
    qualification_conversion
};

struct QualifiedTypeQuery {
    QualifiedType source;
    QualifiedType target;
    QualifiedQueryKind kind = QualifiedQueryKind::type_equality;
};

enum class QualifiedQueryState : std::uint8_t {
    ok,
    unknown_type,
    unsupported_form,
    invalid_qualifiers,
    invalid_reference,
    invalid_query
};

struct QualifiedTypeResult {
    QualifiedQueryState state = QualifiedQueryState::ok;
    bool compatible = false;
};

// Equality compares all qualifiers and the reference kind. Conversion is
// directional, from source to target, and models qualification changes only.
// For non-reference types, outermost cv is ignored during conversion. For
// references, the reference kinds must match and all cv levels are retained.
// Reference binding, temporary materialization, base conversions, arrays,
// functions and member pointers are outside this flattened model.
QualifiedTypeResult query_qualified_type(QualifiedTypeQuery const& query) noexcept;
Outcome<std::vector<QualifiedTypeResult>> qualified_type_queries_cpu(
    std::vector<QualifiedTypeQuery> const& queries);

} } // namespace cxc::gpu_compile
