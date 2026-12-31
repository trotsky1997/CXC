// SPDX-License-Identifier: Apache-2.0
// Compare in-place relaxation with the assembler's explicit short forms.
// Neither path consults the other's labels or output bytes.
#include "native/x86/assembler.h"

namespace {

using namespace native;

bool equal(const CodeFixup& a, const CodeFixup& b)
{
	return a.offset == b.offset && a.target == b.target && a.addend == b.addend && a.subtrahend == b.subtrahend &&
		a.end == b.end && a.absolute == b.absolute && a.branch == b.branch && a.kind == b.kind;
}

bool emit(Assembler& a, unsigned mask, bool compact)
{
	// A real function can start well inside an existing .text section.
	a.nops(29);
	const auto end = a.new_label();
	const auto start = a.new_label();
	const auto local = a.new_label();
	const auto far = a.new_label();
	a.bind(start);
	a.jcc(CC_NE, far);
	a.call_symbol(71);
	std::vector<int32_t> sites;
	std::vector<int64_t> saved{ 0 };
	for (unsigned i = 0; i < 8; ++i)
	{
		if (i == 2)
			a.bind(local);
		if (i == 5)
		{
			a.jmp_short(local);
			a.symbol_immediate(19, 11, 8, false);
			a.call_label(start);
		}
		sites.push_back(static_cast<int32_t>(a.size()));
		const bool shorten = mask & (1u << i);
		const bool conditional = i % 2 == 0;
		const auto target = i < 4 ? end : start;
		const auto cond = static_cast<Cond>((i + mask) & 15);
		if (conditional)
			!compact&& shorten ? a.jcc_short(cond, target) : a.jcc(cond, target);
		else
			!compact&& shorten ? a.jmp_short(target) : a.jmp(target);
		saved.push_back(saved.back() + (shorten ? (conditional ? 4 : 3) : 0));
	}
	a.bind(end);
	a.call_symbol(73);
	a.label_offset32(end, local);
	a.nops(130);
	a.bind(far);
	a.jmp(start);
	a.ret();
	return (!compact || a.compact_branches(sites, saved)) && a.resolve_labels();
}

bool boundary(bool backwards, int padding, bool fits)
{
	std::vector<uint8_t> code;
	Assembler a(code);
	const auto label = a.new_label();
	if (backwards)
		a.bind(label);
	a.nops(backwards ? padding : 0);
	const int32_t at = static_cast<int32_t>(a.size());
	a.jcc(CC_NE, label);
	a.nops(backwards ? 0 : padding);
	if (!backwards)
		a.bind(label);
	return a.compact_branches({ at }, { 0, 4 }) && a.resolve_labels() == fits;
}

} // namespace

int main()
{
	for (unsigned mask = 0; mask < 256; ++mask)
	{
		std::vector<uint8_t> compact, explicit_forms;
		Assembler a(compact), b(explicit_forms);
		if (!emit(a, mask, true) || !emit(b, mask, false) || compact != explicit_forms)
			return 1;
		for (uint32_t slot = 0; slot < 4; ++slot)
			if (a.label_position(slot) != b.label_position(slot))
				return 2;
		if (a.fixups().size() != 3 || b.fixups().size() != 3)
			return 3;
		for (uint32_t i = 0; i < 3; ++i)
			if (!equal(a.fixups()[i], b.fixups()[i]))
				return 4;
	}
	// Signed eight-bit distances. Backward jumps include the instruction.
	if (!boundary(false, 127, true) || !boundary(false, 128, false) || !boundary(true, 126, true) ||
		!boundary(true, 127, false))
		return 5;
	std::vector<uint8_t> code;
	Assembler a(code);
	a.jmp(a.new_label());
	if (a.compact_branches({ 0 }, { 0, 4 }) || a.compact_branches({ 0 }, { 0 }) || a.compact_branches({ -1 }, { 0, 3 }))
		return 6;
	if (!a.compact_branches({ 0 }, { 0, 3 }) || a.resolve_labels())
		return 7;
	return 0;
}
