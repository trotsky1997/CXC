// SPDX-License-Identifier: Apache-2.0
#include "lowir/text_writer.h"
#include <sys/resource.h>

namespace {
using namespace lowir;

SymbolId add(Program& program, const std::string& name, unsigned value)
{
	Signature signature{};
	signature.result = Type::scalar(TypeKind::I32);
	const auto id = program.symbol_for(program.names.intern(name.data(), static_cast<uint32_t>(name.size())));
	program.declare_function(id, SymbolKind::FunctionDefinition, program.add_signature(signature));
	auto& body = *program.functions[program.symbols[id].detail].body;
	body.blocks.push_back({ program.names.intern("entry", 5), 0, 0, BlockKind::Plain });
	body.layout.push_back(0);
	body.literals.push_back({ value, 0 });
	Instruction ret{};
	ret.op = Opcode::Return;
	ret.type = signature.result;
	ret.result = kNoId;
	ret.next = kNoId;
	ret.ops[0] = Value::make(ValueKind::Integer, 0);
	body.instructions.push_back(ret);
	return id;
}

// Refuse new descriptors only in this child, then restore the soft limit.
// No fake temporary-file provider or replacement writer is involved.
bool failed_spill(Program& program, SymbolId large)
{
	DefinitionStream failed;
	struct rlimit prior;
	if (getrlimit(RLIMIT_NOFILE, &prior) != 0)
		return false;
	struct rlimit limit = prior;
	limit.rlim_cur = 0;
	if (setrlimit(RLIMIT_NOFILE, &limit) != 0)
		return false;
	failed.append(program, large);
	if (setrlimit(RLIMIT_NOFILE, &prior) != 0)
		return false;
	return !failed.empty() && !write_program_file(program, failed, "failed.ir");
}
}

int main()
{
	using namespace lowir;
	Program program;
	const auto a = add(program, "first", 7);
	const auto b = add(program, std::string(1 << 20, 'b'), 17);
	const auto c = add(program, std::string((1 << 20) + 13, 'c'), 29);
	const auto d = add(program, "tail", 42);
	if (!failed_spill(program, b))
		return 1;
	const auto original = program.order;
	DefinitionStream stream;
	for (uint32_t i = 0; i < original.size(); ++i)
	{
		program.order = { original[i] };
		if (!write_program_file(program, "part" + std::to_string(i) + ".ir"))
			return 2;
		stream.append(program, original[i]);
	}
	program.order = original;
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
