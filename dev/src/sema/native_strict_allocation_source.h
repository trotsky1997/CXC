// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <string>

class SourcePositions;
namespace syntax { struct Declarator; struct FunctionBody; }
namespace sema {
struct SemanticGraph;
struct Binding;
struct FunctionEntity;
struct VariableEntity;

// Passed only by the selected-runtime provisional audit request, using
// the actual SDK discovery pinned physical role image.
struct NativeAllocationRoleSource {
    std::string path,text;
    std::uint64_t device=0,inode=0;
};
// Exact typed lexical source identity, not a finalized Strict receipt.
struct NativeAllocationSourceIdentity {
    const FunctionEntity* function=nullptr;
    const FunctionEntity* allocate=nullptr;
    const FunctionEntity* release=nullptr;
    const VariableEntity* private_cell=nullptr;
    std::uint64_t extent=0;
};

// Only the two physically selected SDK declaration tokens may be candidates.
// Caller must prove that the role path was pinned to the actual validated
// selected SDK image and the corresponding archive; this routine alone
// cannot authorize an external call.
enum class NativeAllocationRole { none, allocate, release };
NativeAllocationRole classify_native_allocation_role(
    const SemanticGraph&,const Binding*,const syntax::Declarator*,
    const SourcePositions&,const std::string& pinned_path,const std::string& pinned_text,
    std::uint64_t pinned_device,std::uint64_t pinned_inode);

// Caller collects exactly one role binding each from that physical source,
// with no other redeclaration/definition, before asking for body coverage.
NativeAllocationSourceIdentity check_native_allocation_source(
    const SemanticGraph&,const FunctionEntity*,const syntax::FunctionBody&,
    const FunctionEntity* allocate,const FunctionEntity* release);
}
