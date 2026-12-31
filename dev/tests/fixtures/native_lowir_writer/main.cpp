// SPDX-License-Identifier: Apache-2.0
#include "lowir/text_writer.h"

namespace {
using namespace lowir;

SymbolId function(Program& program, const std::string& name, TypeKind kind, Literal bits)
{
	Signature signature{};
	signature.result = Type::scalar(kind);
	const SymbolId id = program.symbol_for(program.names.intern(name.data(), static_cast<uint32_t>(name.size())));
	program.declare_function(id, SymbolKind::FunctionDefinition, program.add_signature(signature));
	auto& body = *program.functions[program.symbols[id].detail].body;
	body.blocks.push_back({ program.names.intern("entry", 5), 0, 0, BlockKind::Plain });
	body.layout.push_back(0);
	body.literals.push_back(bits);
	Instruction ret{};
	ret.op = Opcode::Return;
	ret.type = signature.result;
	ret.result = kNoId;
	ret.next = kNoId;
	ret.ops[0] = Value::make(float_rank(kind) ? ValueKind::Float : ValueKind::Integer, 0);
	if (float_rank(kind))
		ret.ops[0].float_kind = kind;
	body.instructions.push_back(ret);
	return id;
}
}

int main(int argc, char**)
{
	using namespace lowir;
	Program program;
	const SymbolId a = function(program, "binary32", TypeKind::F32, { 1, 0 });
	const SymbolId b = function(program, std::string(1 << 20, 'b'), TypeKind::F64, { 0x3fb999999999999aull, 0 });
	const SymbolId c = function(program, std::string((1 << 20) + 13, 'c'), TypeKind::F80, { 0x8000000000000001ull, 0xbfff });
	const SymbolId d = function(program, "integer", TypeKind::I128, { 0, 1ull << 63 });
	DefinitionStream stream;
	stream.append(program, a);
	stream.append(program, b);
	if (argc > 1)
	{
		if (stream.empty() || write_program_file(program, stream, "failed.ir"))
			return 1;
		stream.append(program, c);
		return write_program_file(program, stream, "retry.ir") ? 2 : 42;
	}
	stream.append(program, c);
	stream.append(program, d);
	if (!write_program_file(program, "ordered.ir") || !write_program_file(program, stream, "streamed.ir"))
		return 3;
	program.order = { d, c, a, b };
	std::string text;
	write_program(program, text);
	std::FILE* file = std::fopen("canonical.ir", "wb");
	if (!file || std::fwrite(text.data(), 1, text.size(), file) != text.size() || std::fclose(file))
		return 4;
	for (auto& fn : program.functions)
		fn.body.reset();
	stream.reorder({ 3, 2, 0, 1 });
	if (!write_program_file(program, stream, "reordered.ir"))
		return 5;
	return 42;
}
