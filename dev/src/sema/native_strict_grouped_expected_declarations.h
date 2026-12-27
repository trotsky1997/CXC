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
};
NativeStrictScopeResult CheckNativeStrictGroupedDeclarations(const syntax::TranslationUnit&,
    uint32_t builtin_begin,uint32_t builtin_end,const SemanticGraph&,unsigned edition,Analyzer&,
    const NativeStrictSummarySet&,NativeStrictGroupedDeclarationObservation&);
}
