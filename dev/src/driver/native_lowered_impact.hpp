// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir/text_writer.h"
#include "sema/editor_json_bytes.h"
#include "support/content_sha256.h"
#include <map>
#include <set>
#include <sstream>
#include <string>

namespace driver {

// Keep the object sink in control of boundaries, thunks and ordering.
// Capture each lowered definition before its body is released. This never
// covers global initializers, interposition, indirect targets or C++ lookup.
class NativeLoweredImpact final : public lowir::DefinitionSink
{
	using Id = lowir::SymbolId;
	struct Row
	{
		std::string boundary, definition;
		std::set<Id> callees;
		uint32_t indirect = 0;
	};
	lowir::DefinitionSink* sink_;
	std::map<Id, Row> rows_;
	const char* reason_ = nullptr;
	uint32_t edges_ = 0;
	size_t rendered_ = 0;
	// The CX driver itself emits over 8,000 function symbols in its largest
	// TU. Keep independent caps on rows, edges, text and the serialized array.
	static constexpr size_t max_functions = 12288;
	static constexpr size_t max_report = 6 * 1024 * 1024;
	static constexpr size_t max_rendered = 64 * 1024 * 1024;

	static std::string digest(const std::string& bytes)
	{
		uint8_t value[32];
		cxc::content_identity::sha256_bytes(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), value);
		const char* hex = "0123456789abcdef";
		std::string result;
		result.reserve(64);
		for (auto byte : value)
		{
			result += hex[byte >> 4];
			result += hex[byte & 15];
		}
		return result;
	}
	void unavailable() { reason_ = "unavailable-lowering"; }
	void limit() { reason_ = "observation-budget"; }
	void observe(const lowir::Program& program, Id id)
	{
		if (reason_)
			return;
		if (rows_.size() >= max_functions)
			return limit();
		if (id >= program.symbols.size())
			return unavailable();
		const auto& symbol = program.symbols[id];
		if (symbol.kind != lowir::SymbolKind::FunctionDefinition || symbol.detail >= program.functions.size())
			return unavailable();
		const auto& function = program.functions[symbol.detail];
		if (!function.body || function.signature >= program.signatures.size())
			return unavailable();
		const auto& body = *function.body;
		if (body.instructions.size() > 131072 || body.operands.size() > 524288 || body.temps.size() > 131072 ||
			body.slots.size() > 65536 || body.layout.size() > 65536 ||
			program.signatures[function.signature].parameter_count > 4096)
			return limit();
		auto pair = rows_.emplace(id, Row{});
		if (!pair.second)
		{
			reason_ = "ambiguous-symbol";
			return;
		}
		auto& row = pair.first->second;
		for (auto index : body.layout)
		{
			const auto& block = body.blocks[index];
			for (auto i = block.first; i != lowir::kNoId; i = body.instructions[i].next)
			{
				const auto& inst = body.instructions[i];
				if (inst.op != lowir::Opcode::Call)
					continue;
				if (!inst.ops[0].is(lowir::ValueKind::Symbol))
					++row.indirect;
				else if (row.callees.insert(inst.ops[0].index).second && ++edges_ > 32768)
					return limit();
			}
		}
		std::string boundary, definition;
		lowir::write_definition_observation(program, id, boundary, definition);
		if (boundary.size() > max_rendered - rendered_)
			return limit();
		rendered_ += boundary.size();
		if (definition.size() > max_rendered - rendered_)
			return limit();
		rendered_ += definition.size();
		row.boundary = digest(boundary);
		row.definition = digest(definition);
	}

	// Late resolution keeps names valid when callees were forward declared.
	static std::string name(const lowir::Program& program, Id id)
	{
		if (id >= program.symbols.size())
			return {};
		const auto& symbol = program.symbols[id];
		if (!lowir::is_function_kind(symbol.kind))
			return {};
		const auto key = symbol.metadata.object ? symbol.metadata.object : symbol.name;
		if (!key || key >= program.names.size() || program.names.length(key) > 1024)
			return {};
		std::string result(program.spelling(key), program.names.length(key));
		for (unsigned char c : result)
			if (c < 32 || c > 126)
				return {};
		return result;
	}
	void functions(const lowir::Program& program, std::ostringstream& out)
	{
		using sema::editor_dump_detail::WriteString;
		std::map<std::string, Id> sorted;
		size_t names = 0;
		for (const auto& entry : rows_)
		{
			auto key = name(program, entry.first);
			if (key.empty())
				return unavailable();
			names += key.size();
			if (names > max_report)
				return limit();
			if (!sorted.emplace(key, entry.first).second)
			{
				reason_ = "ambiguous-symbol";
				return;
			}
		}
		bool first = true;
		for (const auto& entry : sorted)
		{
			const auto& row = rows_.at(entry.second);
			if (!first)
				out << ',';
			first = false;
			out << "{\"name\":";
			WriteString(out, entry.first);
			out << ",\"interfaceSha256\":\"" << row.boundary << "\",\"definitionSha256\":\"" << row.definition
				<< "\",\"indirectCalls\":" << row.indirect << ",\"callees\":[";
			std::set<std::string> calls;
			for (auto callee : row.callees)
			{
				auto target = name(program, callee);
				if (target.empty())
					return unavailable();
				names += target.size();
				if (names > max_report)
					return limit();
				calls.insert(target);
			}
			bool comma = false;
			for (const auto& target : calls)
			{
				if (comma)
					out << ',';
				comma = true;
				WriteString(out, target);
			}
			out << "]}";
		}
	}

public:
	explicit NativeLoweredImpact(lowir::DefinitionSink* sink) : sink_(sink) {}
	void append(const lowir::Program& program, Id id) override
	{
		observe(program, id);
		sink_->append(program, id);
	}
	void reorder(const std::vector<uint32_t>& order) override { sink_->reorder(order); }
	bool needs_boundaries() const override { return sink_->needs_boundaries(); }
	bool reads_jump_thunks() const override { return sink_->reads_jump_thunks(); }

	void finish(const lowir::Program& program, bool streamed, std::string& json)
	{
		size_t expected = 0;
		for (Id i = 0; i < program.symbols.size() && !reason_; ++i)
		{
			if (program.symbols[i].kind != lowir::SymbolKind::FunctionDefinition)
				continue;
			++expected;
			if (!streamed)
				observe(program, i);
			else if (!rows_.count(i))
				unavailable();
		}
		if (!reason_ && rows_.size() != expected)
			unavailable();
		std::ostringstream list;
		if (!reason_)
			functions(program, list);
		const auto content = list.str();
		if (!reason_ && (!list || content.size() > max_report))
			limit();
		json += ",\"loweredDefinitions\":{\"schema\":\"cxc.native-lowered-definitions.v1\","
				"\"scope\":\"pre-optimization-lowir\",\"reusable\":false,\"complete\":";
		json += reason_ ? "false" : "true";
		json += ",\"reason\":\"";
		json += reason_ ? reason_ : "observed";
		json += "\",\"functions\":[";
		if (!reason_)
			json += content;
		json += "]}";
	}
};
} // namespace driver
