// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "opt/optimizer.h"

namespace opt {

// Synchronous, non-owning policy for one optimizer invocation. Wave runners
// and allocation passes borrow it only until their enclosing call returns.
// The source-required (O0) path needs no optimization scratch.
class Simplifier
{
public:
	struct Work
	{
		const OptimizerOptions& options;
		std::vector<uint8_t>& nounwind;
		const std::vector<uint8_t>& unwritten;
		const std::vector<uint8_t>& sealed;
		uint32_t& return_table_names;
		std::vector<uint32_t>& unrolled;
	};

	Simplifier(lowir::Program& p, OptimizerStats& s) : program(p), stats(s), work(nullptr) {}
	Simplifier(lowir::Program& p, OptimizerStats& s, Work& w) : program(p), stats(s), work(&w) {}
	Simplifier(const Simplifier&) = delete;
	Simplifier& operator=(const Simplifier&) = delete;
	void operator()(lowir::SymbolId symbol) const;

private:
	lowir::Program& program;
	OptimizerStats& stats;
	const Work* work;
};

} // namespace opt
