// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "sema/native_typed_facts.h"

namespace sema::native_impact_detail {
void write_declaration_observations(
	std::ostream& out, const syntax::SyntaxUnit& unit, const SemanticGraph* graph, const std::string& source);
} // namespace sema::native_impact_detail
