// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <cstdint>
namespace syntax { struct Expr; }
namespace sema {
struct FunctionEntity;
struct VariableEntity;
// Unit-local actual semantic identities. Never serialized, never reused
// across semantic graphs, never a Strict or result-ABI certificate.
struct NativeExpectedProjectionRead {
    const syntax::Expr* leaf=nullptr;
    const FunctionEntity* function=nullptr;
    const VariableEntity* owner=nullptr;
    const FunctionEntity* callee=nullptr;
    const FunctionEntity* getter=nullptr;
    const VariableEntity* storage=nullptr;
    const VariableEntity* active=nullptr;
    const VariableEntity* nested=nullptr;
};
// Sparse observational result for the actual plan builder. No semantic
// request or permission depends on diagnostics, and absent layout is not
// read as an object size/offset.
enum class NativeExpectedProjectionRejection : uint32_t {
    None, NoConstraints, WalkIncomplete, Truncated, RowCount, RowIdentity,
    DestinationIdentity, OwnerLayout, StorageField, TagField, UnionLayout,
    ActiveField, GuardShape, UnexpectedValueLeaves, ErrorLayout,
    NestedField, ReadIdentity, DuplicateRead, TotalCount, LayoutPrerequisite, LayoutRequest
};
struct NativeExpectedProjectionDiagnostic {
    NativeExpectedProjectionRejection reason=NativeExpectedProjectionRejection::None;
    uint32_t rows=0,verified=0,row=0,layout_present=0,layout_complete=0,layout_state=0,layout_known=0,field_known=0,field_ordinal=0;
    uint64_t size=0,align=0,field_offset_bits=0;
};
struct NativeExpectedProjectionPlan {
    std::array<NativeExpectedProjectionRead,6> reads{};
};
}
