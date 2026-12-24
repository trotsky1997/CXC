#include "gpu_compile/semantic_type_query_columns.hpp"
#include "sema/type_table.h"

#include <cassert>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

// Harness entry point: the records are created by TypeTable and assigned
// explicit IDs by the caller, matching the integration contract of the
// lowering API.
void CheckSemanticTypeQueryColumnsUnit(sema::TypeTable& types) {
    const sema::Type* integer = types.fundamental(sema::FundamentalType::Int);
    const sema::Type* const_integer = types.qualified(integer, sema::kConst);
    const sema::Type* pointer = types.pointer(integer);
    const sema::Type* const_pointer = types.qualified(pointer, sema::kConst);
    const sema::Type* reference = types.reference(integer, false);

    std::vector<SemanticTypeRecord> records{
        {1, 1, integer},
        {2, 1, const_integer},
        {3, 3, pointer},
        {4, 3, const_pointer},
        {5, 5, reference}
    };

    SemanticTypeLoweringResult equality = lower_semantic_type_query(
        records, 1, 2, QualifiedQueryKind::type_equality);
    assert(equality.state == SemanticTypeLoweringState::ok);
    assert(equality.value.source.original_type_id == 1);
    assert(equality.value.target.original_type_id == 2);
    assert(equality.value.source.canonical_type_id == 1);
    assert(!query_semantic_type_column(equality.value).compatible);

    SemanticTypeLoweringResult pointer_query = lower_semantic_type_query(
        records, 3, 4, QualifiedQueryKind::type_equality);
    assert(pointer_query.state == SemanticTypeLoweringState::ok);
    assert(pointer_query.value.query.source.pointer_qualifiers.size() == 1);
    assert(pointer_query.value.query.target.pointer_qualifiers.size() == 1);
    assert(query_semantic_type_column(pointer_query.value).state == QualifiedQueryState::ok);

    SemanticTypeLoweringResult reference_query = lower_semantic_type_query(
        records, 5, 5, QualifiedQueryKind::type_equality);
    assert(reference_query.state == SemanticTypeLoweringState::ok);
    assert(reference_query.value.query.source.reference == ReferenceKind::lvalue);

    const sema::Type* array = types.array(integer, 4);
    records.push_back({6, 6, array});
    SemanticTypeLoweringResult unsupported = lower_semantic_type_query(
        records, 6, 6, QualifiedQueryKind::type_equality);
    assert(unsupported.state == SemanticTypeLoweringState::unsupported_type);
}

} // namespace
} } // namespace cxc::gpu_compile
