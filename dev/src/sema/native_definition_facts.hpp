// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "sema/native_typed_facts.h"
#include <unordered_map>

namespace sema::native_definition_detail {
void write_definition_facts(std::ostream& out, const syntax::SyntaxUnit& unit, const SemanticGraph* graph,
	const std::unordered_map<const Entity*, uint32_t>& ids, bool imported, uint64_t direct_calls);
void write_impact_facts(std::ostream& out, const syntax::SyntaxUnit& unit, const SemanticGraph* graph,
	NativeTypedFactsWork& work, const std::string& source);
} // namespace sema::native_definition_detail
