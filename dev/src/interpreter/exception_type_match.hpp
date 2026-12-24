// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "scalar.hpp"

namespace cxc::interpret {
struct ExceptionTypeMatch {
    bool matched = false;
    std::int64_t adjustment = 0;
};

// Uses the native frontend's actual RTTI global data and role-bearing vtable
// identities. No host type_info, host object pointer or source type parser.
bool pointer_exception_type(const lowir::Program&, lowir::SymbolId);
Result<ExceptionTypeMatch> match_exception_type(const lowir::Program&,
    lowir::SymbolId thrown, lowir::SymbolId caught);
}
