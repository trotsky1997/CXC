// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_parser_plan.h"
#include "native/object/object_file.h"
#include "support/json_string.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace driver {
// Freeze the checked x64 parser before the emitter releases its ObjectFile.
// LowIR identities assign roles. Only the final object owns names, contents
// and relocation positions. Never infer a role from the name of a symbol.
struct StrictParserLedger
{
	using File = native::object::ObjectFile;
	using Plan = native::NativeStrictParserMachinePlan;
	using Ranges = std::vector<native::MachineFunctionRange>;
	using Machine = native::NativeStrictMachineResult;
	struct Entry
	{
		std::string name, bytes, role;
		uint32_t symbol, binding;
		std::size_t uses = 0;
		bool operator==(const Entry&) const = default;
	};
	struct Reference
	{
		std::string owner, target;
		uint32_t offset, type;
		bool operator==(const Reference&) const = default;
	};
	struct Test
	{
		std::string word;
		uint32_t phase, offset_mode, enum_value, result, prefix_length;
		bool exact, group_end;
		bool operator==(const Test&) const = default;
	};
	bool verified = false, caller = false;
	std::size_t machine_calls = 0, machine_literals = 0;
	std::vector<Entry> functions, literals;
	std::vector<Reference> references;
	std::vector<Test> tests;
	std::vector<std::string> spelling;
	std::string external;
	uint32_t heap_offset = UINT32_MAX, size_offset = UINT32_MAX, local_offset = UINT32_MAX;
	uint32_t vendor_start = UINT32_MAX, separator = UINT32_MAX, linux_result = UINT32_MAX;
	bool operator==(const StrictParserLedger&) const = default;

	bool build(const File& o, const Plan& p, const Ranges& ranges, const Machine& machine)
	{
		StrictParserLedger next;
		const bool ok = next.capture(o, &p, ranges, machine, UINT32_MAX);
		*this = ok ? std::move(next) : StrictParserLedger{};
		return ok;
	}
	bool build_caller(const File& o, const Ranges& ranges, const Machine& machine, uint32_t target)
	{
		StrictParserLedger next;
		const bool ok = next.capture(o, nullptr, ranges, machine, target);
		*this = ok ? std::move(next) : StrictParserLedger{};
		return ok;
	}

	void write(support::JsonWriter& out) const
	{
		if (!verified)
			return;
		out << ",\"parserUnitPhysicalVerified\":true,\"parserUnitRole\":\"" << (caller ? "caller" : "parser")
			<< "\",\"parserUnitExternal\":";
		support::write_json_string(out, external);
		out << ",\"parserUnitHeapOffset\":" << heap_offset << ",\"parserUnitSizeOffset\":" << size_offset
			<< ",\"parserUnitLocalOffset\":" << local_offset << ",\"parserUnitVendorStart\":" << vendor_start
			<< ",\"parserUnitSeparator\":" << separator << ",\"parserUnitLinuxResult\":" << linux_result
			<< ",\"parserUnitFunctions\":[";
		entries(out, functions);
		out << "],\"parserUnitLiterals\":[";
		entries(out, literals);
		out << "],\"parserUnitReferences\":[";
		bool comma = false;
		for (const auto& r : references)
		{
			if (comma)
				out << ",";
			comma = true;
			out << "{\"owner\":";
			support::write_json_string(out, r.owner);
			out << ",\"target\":";
			support::write_json_string(out, r.target);
			out << ",\"offset\":" << r.offset << ",\"type\":" << r.type << "}";
		}
		out << "],\"parserUnitSpelling\":[";
		comma = false;
		for (const auto& name : spelling)
		{
			if (comma)
				out << ",";
			comma = true;
			support::write_json_string(out, name);
		}
		out << "],\"parserUnitTests\":[";
		comma = false;
		for (const auto& t : tests)
		{
			if (comma)
				out << ",";
			comma = true;
			out << "{\"phase\":" << t.phase << ",\"offsetMode\":" << t.offset_mode << ",\"word\":";
			support::write_json_string(out, t.word);
			out << ",\"enumValue\":" << t.enum_value << ",\"exact\":" << (t.exact ? "true" : "false")
				<< ",\"groupEnd\":" << (t.group_end ? "true" : "false") << ",\"result\":" << t.result
				<< ",\"prefixLength\":" << t.prefix_length << "}";
		}
		out << "]";
	}

private:
	static void entries(support::JsonWriter& out, const std::vector<Entry>& rows)
	{
		bool comma = false;
		for (const auto& row : rows)
		{
			if (comma)
				out << ",";
			comma = true;
			out << "{\"name\":";
			support::write_json_string(out, row.name);
			if (!row.role.empty())
			{
				out << ",\"binding\":" << row.binding << ",\"role\":";
				support::write_json_string(out, row.role);
			}
			out << ",\"hex\":\"";
			static constexpr char hex[] = "0123456789abcdef";
			for (unsigned char c : row.bytes)
			{
				const char pair[] = { hex[c >> 4], hex[c & 15], 0 };
				out << pair;
			}
			out << "\"}";
		}
	}

	bool identity(const File& o, uint32_t index, std::string& name) const
	{
		if (!index || index >= o.symbols.size())
			return false;
		const auto& sym = o.symbols[index];
		const auto at = std::size_t(sym.name);
		if (!at || at >= o.strings.size() || sym.alternate_entry ||
			sym.visibility != native::object::Visibility::Default)
			return false;
		std::size_t n = 0;
		while (n <= 1024 && n < o.strings.size() - at && o.strings[at + n])
			++n;
		if (!n || n > 1024 || n == o.strings.size() - at)
			return false;
		name.assign(o.strings.data() + at, n);
		for (const auto& x : functions)
			if (x.name == name)
				return false;
		for (const auto& x : literals)
			if (x.name == name)
				return false;
		return true;
	}
	static bool payload(const File& o, uint32_t index, std::size_t limit, std::string& bytes)
	{
		const auto& sym = o.symbols[index];
		if (!sym.section || sym.section >= o.sections.size() || !sym.size || sym.size > limit)
			return false;
		const auto& sec = o.sections[sym.section];
		if (sec.bytes.size() != sec.size || sym.value > sec.size || sym.size > sec.size - sym.value)
			return false;
		bytes.assign(reinterpret_cast<const char*>(sec.bytes.data() + sym.value), sym.size);
		return true;
	}
	// Count occurrences, not just distinct symbols. An ordinal and a
	// predicate may share a literal but each owns a separate PC32 field.
	bool word(const File& o, uint32_t id, bool empty, std::string& name, std::size_t& remaining)
	{
		using namespace native::object;
		for (auto& entry : literals)
			if (entry.symbol == id)
			{
				name = entry.name;
				++entry.uses;
				return (entry.bytes.size() == 1) == empty;
			}
		std::string bytes;
		if (!identity(o, id, name) || !payload(o, id, 4096, bytes) || bytes.size() > remaining ||
			(bytes.size() == 1) != empty || bytes.find('\0') != bytes.size() - 1)
			return false;
		const auto& sym = o.symbols[id];
		const auto& sec = o.sections[sym.section];
		if (sym.type != SymbolType::Object || sym.binding != Binding::Local || sec.kind != SectionKind::Rodata ||
			sec.group != kNoGroup || !sec.relocations.empty())
			return false;
		remaining -= bytes.size();
		literals.push_back({ name, std::move(bytes), "", id, 0, 1 });
		return true;
	}
	bool occurrences(const File& o, const Plan& p)
	{
		if (p.tests.empty() || p.tests.size() > 256 || p.spelling_literals.size() < 2 ||
			p.spelling_literals.size() > 65 || !p.vendor_start || p.vendor_start >= 4096 || p.separator > 127 ||
			p.linux_result >= p.spelling_literals.size() - 1)
			return false;
		heap_offset = p.heap_offset;
		size_offset = p.size_offset;
		local_offset = p.local_offset;
		vendor_start = p.vendor_start;
		separator = p.separator;
		linux_result = p.linux_result;
		std::size_t remaining = 1u << 20;
		for (uint32_t id : p.spelling_literals)
		{
			std::string name;
			if (!word(o, id, spelling.size() + 1 == p.spelling_literals.size(), name, remaining))
				return false;
			spelling.push_back(std::move(name));
		}
		for (const auto& row : p.tests)
		{
			std::string name;
			if (row.word_object != UINT32_MAX)
			{
				if (row.enum_value != UINT32_MAX || !word(o, row.word_object, false, name, remaining))
					return false;
			}
			else if (row.phase != native::ParserPhase::Choice || row.enum_value >= spelling.size() - 1 || !row.exact ||
				row.enum_value != row.result)
				return false;
			tests.push_back({ std::move(name), uint32_t(row.phase), uint32_t(row.offset_mode), row.enum_value,
				row.result, row.prefix_length, row.exact, row.group_end });
		}
		return true;
	}
	static const char* role(const Plan* p, uint32_t id)
	{
		if (id == UINT32_MAX)
			return nullptr;
		if (!p)
			return "forward";
		if (id == p->parse)
			return "parse";
		if (id == p->matches)
			return "match";
		if (id == p->data)
			return "data";
		if (id == p->size)
			return "size";
		if (id == p->storage_data)
			return "raw-data";
		if (id == p->storage_size)
			return "raw-size";
		if (id == p->spelling)
			return "spelling";
		return nullptr;
	}
	bool bodies(const File& o, const Plan* p, const Ranges& ranges, std::size_t& bytes)
	{
		using namespace native::object;
		for (const auto& r : ranges)
		{
			std::string name, code;
			const auto* tag = role(p, r.lowir_symbol);
			if (!tag || r.transfers.owner != r.lowir_symbol || r.transfers.arithmetic || !r.transfers.pairs.empty() ||
				!identity(o, r.object_symbol, name) || !payload(o, r.object_symbol, (1u << 20) - bytes, code))
				return false;
			for (const auto& e : functions)
				if (e.role == tag)
					return false;
			const auto& sym = o.symbols[r.object_symbol];
			const auto binding = !p || r.lowir_symbol == p->parse ? Binding::Global
				: r.lowir_symbol == p->matches                    ? Binding::Local
																  : Binding::Weak;
			if (sym.type != SymbolType::Function || sym.binding != binding || sym.value != r.offset ||
				sym.size != r.size || sym.section != r.section || o.sections[r.section].kind != SectionKind::Text)
				return false;
			bytes += r.size;
			functions.push_back({ name, std::move(code), tag, r.object_symbol, uint32_t(binding) });
		}
		return true;
	}
	bool reference(const Ranges& ranges, const native::MachineFunctionRange& r, const Entry& owner,
		const native::object::Relocation& rel, std::size_t& calls, uint32_t target)
	{
		using namespace native::object;
		const auto pos = rel.offset - r.offset;
		if (!pos || r.size - pos < 4 || rel.addend != -4 || references.size() >= 1024)
			return false;
		const auto& code = owner.bytes;
		for (unsigned j = 0; j < 4; ++j)
			if (code[pos + j])
				return false;
		std::string key;
		if (rel.type == R_X86_64_PLT32)
		{
			if (uint8_t(code[pos - 1]) != 0xe8 || calls >= r.transfers.calls.size())
				return false;
			const auto& site = r.transfers.calls[calls++];
			if (site.tail || site.object_symbol != rel.symbol || site.target == UINT32_MAX)
				return false;
			if (caller)
			{
				if (target != rel.symbol || site.target == r.lowir_symbol)
					return false;
				key = external;
			}
			else
			{
				for (std::size_t i = 0; i < ranges.size(); ++i)
					if (ranges[i].lowir_symbol == site.target && functions[i].symbol == rel.symbol)
						key = functions[i].name;
			}
			++machine_calls;
		}
		else if (rel.type == R_X86_64_PC32)
		{
			if (pos < 3 || code[pos - 3] != 0x48 || uint8_t(code[pos - 2]) != 0x8d ||
				(owner.role == "parse" ? code[pos - 1] != 0x0d : owner.role != "spelling" || code[pos - 1] != 5))
				return false;
			for (auto& entry : literals)
				if (entry.symbol == rel.symbol && entry.uses)
				{
					key = entry.name;
					--entry.uses;
					break;
				}
			++machine_literals;
		}
		if (key.empty())
			return false;
		references.push_back({ owner.name, std::move(key), uint32_t(pos), rel.type });
		return true;
	}
	bool sites(const File& o, const Ranges& ranges, uint32_t target)
	{
		// Text can contain more than one retained body. Relocations in
		// debug sections never satisfy a call or literal occurrence.
		std::size_t count = 0;
		for (const auto& sec : o.sections)
			if (sec.kind == native::object::SectionKind::Text)
			{
				if (sec.relocations.size() > 1024 - count)
					return false;
				count += sec.relocations.size();
			}
		for (std::size_t i = 0; i < ranges.size(); ++i)
		{
			const auto& r = ranges[i];
			std::vector<const native::object::Relocation*> ordered;
			for (const auto& rel : o.sections[r.section].relocations)
				if (rel.offset >= r.offset && rel.offset - r.offset < r.size)
					ordered.push_back(&rel);
			std::sort(
				ordered.begin(), ordered.end(), [](const auto* a, const auto* b) { return a->offset < b->offset; });
			uint64_t end = r.offset;
			std::size_t calls = 0;
			for (const auto* rel : ordered)
			{
				if (rel->offset < end || !reference(ranges, r, functions[i], *rel, calls, target))
					return false;
				end = rel->offset + 4;
			}
			if (calls != r.transfers.calls.size())
				return false;
		}
		for (const auto& e : literals)
			if (e.uses)
				return false;
		return references.size() == count;
	}
	// A direct forwarder preserves both incoming argument registers and
	// the returned AL. No instruction may run between the call and POP.
	// The sole rel32 field and its undefined target are checked in sites().
	bool forward_frame(const Machine& m) const
	{
		if (m.instructions != 5 || m.branch_checks != 1 || m.direct_transfer_checks != 1)
			return false;
		const auto& code = functions.front().bytes;
		return code.size() == 11 && code[0] == 0x55 && code[1] == 0x48 && uint8_t(code[2]) == 0x89 &&
			uint8_t(code[3]) == 0xe5 && uint8_t(code[4]) == 0xe8 && code[9] == 0x5d && uint8_t(code[10]) == 0xc3;
	}
	bool capture(const File& o, const Plan* p, const Ranges& ranges, const Machine& m, uint32_t target)
	{
		using namespace native::object;
		caller = !p;
		if (!m.supported() || ranges.size() != (caller ? 1u : 7u) || m.functions != ranges.size() ||
			m.transfer_plan_checks != ranges.size() || !m.instructions || !m.code_bytes || m.code_bytes > (1u << 20) ||
			m.section_checks + 1 != o.sections.size() || m.symbol_checks + 1 != o.symbols.size() ||
			m.jump_tables != (caller ? 0u : 1u) || m.table_padding_bytes > 3 || !o.assembly_symbols.empty())
			return false;
		std::size_t declared = 0;
		for (const auto& sym : o.symbols)
			if (sym.type == SymbolType::Function)
				++declared;
		std::size_t bytes = 0;
		if (declared != ranges.size() + unsigned(caller) || !bodies(o, p, ranges, bytes))
			return false;
		if (p)
		{
			if (!occurrences(o, *p) || m.table_entries + 1 != spelling.size())
				return false;
		}
		else
		{
			if (!identity(o, target, external) || m.table_entries || m.table_padding_bytes)
				return false;
			const auto& sym = o.symbols[target];
			if (sym.section != kUndefinedSection || sym.binding != Binding::Global ||
				sym.type != SymbolType::Function || sym.value || sym.size || !forward_frame(m))
				return false;
		}
		if (!sites(o, ranges, target) || machine_calls != m.direct_transfer_checks ||
			(caller && (references.size() != 1 || references.front().offset != 5)) ||
			bytes != m.code_bytes + 4 * m.table_entries + m.table_padding_bytes ||
			(m.relocation_checks != references.size() &&
				m.relocation_checks != references.size() + 6 * ranges.size() + 5))
			return false;
		verified = true;
		return true;
	}
};
}
