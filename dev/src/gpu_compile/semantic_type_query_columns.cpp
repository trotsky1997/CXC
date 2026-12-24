#include "gpu_compile/semantic_type_query_columns.hpp"

#include <cstddef>

namespace cxc { namespace gpu_compile {
namespace {

SemanticTypeRecord const* find_record(std::vector<SemanticTypeRecord> const& records,
                                      std::uint64_t id) noexcept {
    for (SemanticTypeRecord const& record : records)
        if (record.type_id == id) return &record;
    return nullptr;
}

bool object_base(sema::TypeKind kind) noexcept {
    return kind == sema::TypeKind::Fundamental || kind == sema::TypeKind::Class ||
           kind == sema::TypeKind::Enum;
}

SemanticTypeLoweringState lower_one(std::vector<SemanticTypeRecord> const& records,
                                    SemanticTypeRecord const& record,
                                    SemanticTypeQueryColumn& out) {
    if (record.type_id == 0 || record.canonical_id == 0 || record.type == nullptr)
        return SemanticTypeLoweringState::invalid_record;

    out.original_type_id = record.type_id;
    out.canonical_type_id = record.canonical_id;
    out.query_type.base = record.canonical_id;

    const sema::Type* current = record.type;
    // References are outer wrappers and their referred-to type is the next
    // record in the actual semantic graph. Its ID is found by pointer identity.
    if (current->kind == sema::TypeKind::LValueReference ||
        current->kind == sema::TypeKind::RValueReference) {
        out.query_type.reference = current->kind == sema::TypeKind::LValueReference
            ? ReferenceKind::lvalue : ReferenceKind::rvalue;
        current = current->element;
        if (current == nullptr) return SemanticTypeLoweringState::invalid_record;
    }

    std::vector<TypeQualifier> pointer_qualifiers;
    while (current->kind == sema::TypeKind::Pointer) {
        if ((current->cv & (sema::kAtomic | sema::kRestrict)) != 0)
            return SemanticTypeLoweringState::unsupported_type;
        TypeQualifier q = TypeQualifier::none;
        if ((current->cv & sema::kConst) != 0) q = TypeQualifier::const_qualified;
        if ((current->cv & sema::kVolatile) != 0)
            q = q == TypeQualifier::const_qualified ? TypeQualifier::const_volatile
                                                    : TypeQualifier::volatile_qualified;
        pointer_qualifiers.push_back(q);
        current = current->element;
        if (current == nullptr) return SemanticTypeLoweringState::invalid_record;
    }
    if (!object_base(current->kind)) return SemanticTypeLoweringState::unsupported_type;
    if ((current->cv & (sema::kAtomic | sema::kRestrict)) != 0)
        return SemanticTypeLoweringState::unsupported_type;

    // Pointer qualifiers are collected from outside inward by walking the
    // semantic chain. The query representation stores them inside outward.
    for (auto it = pointer_qualifiers.rbegin(); it != pointer_qualifiers.rend(); ++it)
        out.query_type.pointer_qualifiers.push_back(*it);

    TypeQualifier base_q = TypeQualifier::none;
    if ((current->cv & sema::kConst) != 0) base_q = TypeQualifier::const_qualified;
    if ((current->cv & sema::kVolatile) != 0)
        base_q = base_q == TypeQualifier::const_qualified ? TypeQualifier::const_volatile
                                                         : TypeQualifier::volatile_qualified;
    out.query_type.base_qualifiers = base_q;

    // Require the explicit canonical ID to resolve to the same unqualified
    // object identity recorded for this type. Do not manufacture an ID.
    SemanticTypeRecord const* canonical = find_record(records, record.canonical_id);
    if (canonical == nullptr || canonical->type == nullptr ||
        canonical->type->unqualified->kind != current->unqualified->kind ||
        canonical->type->unqualified != current->unqualified)
        return SemanticTypeLoweringState::invalid_record;
    return SemanticTypeLoweringState::ok;
}

} // namespace

SemanticTypeLoweringResult lower_semantic_type_query(
    std::vector<SemanticTypeRecord> const& records,
    std::uint64_t source_type_id,
    std::uint64_t target_type_id,
    QualifiedQueryKind kind) noexcept {
    SemanticTypeLoweringResult out{};
    if (kind != QualifiedQueryKind::type_equality &&
        kind != QualifiedQueryKind::qualification_conversion) {
        out.state = SemanticTypeLoweringState::unsupported_type;
        return out;
    }
    SemanticTypeRecord const* source = find_record(records, source_type_id);
    SemanticTypeRecord const* target = find_record(records, target_type_id);
    if (source == nullptr || target == nullptr) {
        out.state = SemanticTypeLoweringState::unknown_type;
        return out;
    }
    out.state = lower_one(records, *source, out.value.source);
    if (out.state != SemanticTypeLoweringState::ok) return out;
    out.state = lower_one(records, *target, out.value.target);
    if (out.state != SemanticTypeLoweringState::ok) return out;
    if (out.value.source.query_type.base != out.value.target.query_type.base ||
        out.value.source.query_type.pointer_qualifiers.size() !=
            out.value.target.query_type.pointer_qualifiers.size() ||
        out.value.source.query_type.reference != out.value.target.query_type.reference) {
        out.state = SemanticTypeLoweringState::unsupported_type;
        return out;
    }
    out.value.query.source = out.value.source.query_type;
    out.value.query.target = out.value.target.query_type;
    out.value.query.kind = kind;
    return out;
}

QualifiedTypeResult query_semantic_type_column(
    SemanticTypeQueryPair const& column) noexcept {
    return query_qualified_type(column.query);
}

} } // namespace cxc::gpu_compile
