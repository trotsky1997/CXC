// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "sema/native_typed_facts.h"
#include <unordered_map>

namespace sema::native_borrow_detail {
void write_borrow_facts(std::ostream& out, const syntax::SyntaxUnit& unit, const SemanticGraph& graph,
	const std::unordered_map<const Entity*, uint32_t>& ids, const std::vector<const Entity*>& entities);
} // namespace sema::native_borrow_detail
