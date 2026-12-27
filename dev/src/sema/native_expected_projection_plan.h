// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <cstdint>
namespace syntax { struct Expr; struct ValueStmt; }
namespace sema {
struct FunctionEntity;
struct VariableEntity;
struct ClassEntity;
struct Entity;
struct Scope;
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
    const FunctionEntity* boolean_getter=nullptr;
    const VariableEntity* tag=nullptr;
    unsigned guard_bit=2;
    const syntax::Expr* lexical_initializer=nullptr;
    const Scope* lexical_scope=nullptr;
    std::array<const FunctionEntity*,3> lexical_dtors{};
    unsigned lexical_ordinal=0;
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
// Actual whole-provider plan; never serialized or transferred to another
// unit. It is an ordinary lowering plan, not a Strict/ABI certificate.
struct NativeExpectedProviderReturn {
    const FunctionEntity* function=nullptr;
    const syntax::ValueStmt* statement=nullptr;
    const Entity* parameter=nullptr;
    const syntax::Expr* value=nullptr;
    const syntax::Expr* enumerator=nullptr;
    const ClassEntity* result=nullptr;
    const VariableEntity* storage=nullptr;
    const VariableEntity* active=nullptr;
    const VariableEntity* tag=nullptr;
    const VariableEntity* kind=nullptr;
    const VariableEntity* index=nullptr;
    const FunctionEntity* outer=nullptr;
    const FunctionEntity* inner=nullptr;
    const FunctionEntity* getter=nullptr;
    const FunctionEntity* copy=nullptr;
    const FunctionEntity* dtors[4]={};
    bool operator==(const NativeExpectedProviderReturn&)const=default;
};
struct NativeExpectedProviderPlan {
    std::array<NativeExpectedProviderReturn,3> returns{};
    bool operator==(const NativeExpectedProviderPlan&)const=default;
};
}
