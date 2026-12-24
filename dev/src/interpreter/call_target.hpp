// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "frame.hpp"
namespace cxc::interpret {
struct CallTarget {
    lowir::SymbolId symbol = lowir::kNoId;
    lowir::SignatureId signature = lowir::kNoId;
};
// Resolves a direct symbol or an explicitly typed symbolic function address.
// This never converts a byte address into a native machine-code pointer.
Result<CallTarget> resolve_call_target(const lowir::Program&, Frame&, const lowir::Instruction&);
}
