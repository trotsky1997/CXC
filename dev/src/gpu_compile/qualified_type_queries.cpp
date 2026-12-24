#include "qualified_type_queries.hpp"
#include <cstddef>

namespace cxc { namespace gpu_compile {
namespace {

unsigned qualifier_bits(TypeQualifier q) noexcept {
    return static_cast<unsigned>(q);
}

bool valid_qualifiers(QualifiedType const& t) noexcept {
    if (qualifier_bits(t.base_qualifiers) > 3) return false;
    for (TypeQualifier q : t.pointer_qualifiers) {
        if (qualifier_bits(q) > 3) return false;
    }
    return true;
}

bool valid_reference(ReferenceKind r) noexcept {
    return r == ReferenceKind::none || r == ReferenceKind::lvalue ||
           r == ReferenceKind::rvalue;
}

TypeQualifier qualifier_at(QualifiedType const& t, std::size_t level) noexcept {
    return level == 0 ? t.base_qualifiers : t.pointer_qualifiers[level - 1];
}

QualifiedQueryState type_state(QualifiedType const& t) noexcept {
    if (t.form != QualifiedTypeForm::flattened)
        return QualifiedQueryState::unsupported_form;
    if (t.base == 0) return QualifiedQueryState::unknown_type;
    if (!valid_qualifiers(t)) return QualifiedQueryState::invalid_qualifiers;
    if (!valid_reference(t.reference)) return QualifiedQueryState::invalid_reference;
    return QualifiedQueryState::ok;
}

// A change below a pointer level requires const on every intervening
// destination pointer. This prevents unsafe conversions such as T** to
// const T**, while permitting T** to const T* const*.
bool qualification_convertible(QualifiedType const& source,
                               QualifiedType const& target) noexcept {
    const std::size_t depth = source.pointer_qualifiers.size();
    const bool ignore_outer = source.reference == ReferenceKind::none;
    const std::size_t last = ignore_outer && depth != 0 ? depth - 1 : depth;
    if (ignore_outer && depth == 0) return true;
    for (std::size_t level = 0; level <= last; ++level) {
        const unsigned from = qualifier_bits(qualifier_at(source, level));
        const unsigned to = qualifier_bits(qualifier_at(target, level));
        if ((from & to) != from) return false;
        if (from != to) {
            for (std::size_t intervening = level + 1; intervening <= last; ++intervening) {
                if ((qualifier_bits(qualifier_at(target, intervening)) & 1u) == 0)
                    return false;
            }
        }
    }
    return true;
}

} // namespace

QualifiedTypeResult query_qualified_type(QualifiedTypeQuery const& query) noexcept {
    QualifiedTypeResult out{};
    if (query.kind != QualifiedQueryKind::type_equality &&
        query.kind != QualifiedQueryKind::qualification_conversion) {
        out.state = QualifiedQueryState::invalid_query;
        return out;
    }
    out.state = type_state(query.source);
    if (out.state != QualifiedQueryState::ok) return out;
    out.state = type_state(query.target);
    if (out.state != QualifiedQueryState::ok) return out;

    QualifiedType const& source = query.source;
    QualifiedType const& target = query.target;
    if (source.base != target.base || source.reference != target.reference ||
        source.pointer_qualifiers.size() != target.pointer_qualifiers.size())
        return out;

    if (query.kind == QualifiedQueryKind::type_equality) {
        out.compatible = source.base_qualifiers == target.base_qualifiers &&
                         source.pointer_qualifiers == target.pointer_qualifiers;
    } else {
        out.compatible = qualification_convertible(source, target);
    }
    return out;
}

Outcome<std::vector<QualifiedTypeResult>> qualified_type_queries_cpu(
    std::vector<QualifiedTypeQuery> const& queries) {
    Outcome<std::vector<QualifiedTypeResult>> out{};
    out.used = Device::cpu;
    out.value.reserve(queries.size());
    for (QualifiedTypeQuery const& query : queries)
        out.value.push_back(query_qualified_type(query));
    return out;
}

} } // namespace cxc::gpu_compile
