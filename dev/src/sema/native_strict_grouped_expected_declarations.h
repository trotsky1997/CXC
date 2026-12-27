// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/native_strict_scope.h"
namespace sema {
// Source-local declaration evidence only. No body or summary admission,
// no cross-unit semantic pointer, no runtime record/enum counters.
struct NativeStrictGroupedDeclarationObservation {
    std::size_t provider_witnesses=0,caller_witnesses=0,enum_declarations=0,enumerators=0,
        record_declarations=0,record_fields=0,record_bytes=0,
        independent_records=0,independent_fields=0,independent_bytes=0,inert_templates=0,inert_aliases=0;
    std::size_t provider_storage_declarations=0,provider_storage_members=0,provider_unexpected_primaries=0,
        provider_unexpected_guides=0,provider_unexpected_selections=0,provider_primary_declarations=0,
        provider_primary_constraints=0,provider_void_forward_observed=0,provider_void_forward_declarations=0,
        provider_declaration_aliases=0,provider_alias_prototypes=0,provider_identity_assertions=0,
        provider_layout_objects=0,provider_layout_queries=0;
};
NativeStrictScopeResult CheckNativeStrictGroupedDeclarations(const syntax::TranslationUnit&,
    uint32_t builtin_begin,uint32_t builtin_end,const SemanticGraph&,unsigned edition,Analyzer&,
    const NativeStrictSummarySet&,NativeStrictGroupedDeclarationObservation&);
}
