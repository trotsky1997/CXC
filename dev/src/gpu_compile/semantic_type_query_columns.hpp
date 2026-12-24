#pragma once

#include "gpu_compile/qualified_type_queries.hpp"
#include "sema/semantic_types.h"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// IDs are supplied by the caller and are never inferred from addresses or
// table order. `canonical_id` identifies the unqualified base object type.
struct SemanticTypeRecord {
    std::uint64_t type_id = 0;
    std::uint64_t canonical_id = 0;
    const sema::Type* type = nullptr;
};

struct SemanticTypeQueryColumn {
    std::uint64_t original_type_id = 0;
    std::uint64_t canonical_type_id = 0;
    QualifiedType query_type;
};

struct SemanticTypeQueryPair {
    SemanticTypeQueryColumn source;
    SemanticTypeQueryColumn target;
    QualifiedTypeQuery query;
};

enum class SemanticTypeLoweringState : std::uint8_t {
    ok,
    unknown_type,
    unsupported_type,
    invalid_record
};

struct SemanticTypeLoweringResult {
    SemanticTypeLoweringState state = SemanticTypeLoweringState::ok;
    SemanticTypeQueryPair value;
};

// Lowers only object types made from fundamental, class, or enum bases,
// optionally wrapped in pointers and a matching reference. Arrays, functions,
// member pointers, vectors, complex types, dependent/template types, atomic or
// restrict qualifiers, and conversions that need native semantic analysis are
// unsupported. References are represented only when both operands have the
// same reference kind; no binding or temporary materialization is modeled.
SemanticTypeLoweringResult lower_semantic_type_query(
    const std::vector<SemanticTypeRecord>& records,
    std::uint64_t source_type_id,
    std::uint64_t target_type_id,
    QualifiedQueryKind kind) noexcept;

// Runs an already lowered query through the CPU qualified-type implementation.
QualifiedTypeResult query_semantic_type_column(
    const SemanticTypeQueryPair& column) noexcept;

} } // namespace cxc::gpu_compile
