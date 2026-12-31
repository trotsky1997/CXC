// SPDX-License-Identifier: Apache-2.0
#include "lowir/argument_facts.h"
#include "lowir/assembly.h"
#include "lowir/text_reader.h"
#include "lowir/text_writer.h"

namespace {
using namespace lowir;

const char* caller =
	"function @caller() -> f80 {\n"
	"  block ^entry:\n"
	"    call void @sink(12, 7, 9) [argument_type=1:i32, argument_type=2:i64]\n"
	"    call void @sink(-3, 4, 5) [argument_type=1:i32, argument_type=2:i64]\n"
	"    return f80 1.16146145668946531296e+207L\n"
	"}\n";
const char* callee =
	"declare function @sink(%value : f64) -> void [arity=variadic]\n"
	"assembly @raw intel none 1 0 0 0 { text \"ret\" }\n"
	"declare function @opaque() -> void\n"
	"assembly_function @opaque {\n"
	"  block ^entry:\n"
	"    asm @raw()\n"
	"    unreachable\n"
	"}\n";

bool write_text(const char* path, const std::string& text)
{
	std::FILE* file = std::fopen(path, "wb");
	if (!file)
		return false;
	const auto size = std::fwrite(text.data(), 1, text.size(), file);
	return std::fclose(file) == 0 && size == text.size();
}

bool invalid(const std::string& source, const char* expected, const char* path)
{
	Program program;
	std::string error;
	return !read_program_text(program, source, "invalid.ir", error) &&
		error.find("invalid.ir") != std::string::npos && error.find(expected) != std::string::npos &&
		write_text(path, error);
}

bool checked(Program& program)
{
	const SymbolId raw = program.find_symbol(program.names.find("opaque", 6));
	const SymbolId id = program.find_symbol(program.names.find("caller", 6));
	if (raw == kNoId || id == kNoId)
		return false;
	const auto* held = find_assembly_function(program, raw);
	if (!held || !held->body || held->body->instructions.size() != 2 ||
		program.functions[program.symbols[raw].detail].body)
		return false;
	const FunctionBody& body = *program.functions[program.symbols[id].detail].body;
	if (body.instructions.size() != 3 || body.argument_facts.size() != 4)
		return false;
	for (unsigned i = 0; i < 2; ++i)
	{
		const auto value = body.operands[body.instructions[i].extra_first];
		if (value.kind != ValueKind::Float || value.float_kind != TypeKind::F64 ||
			body.literals[value.index].low != (i ? 0xc008000000000000ull : 0x4028000000000000ull))
			return false;
	}
	return true;
}
}

int main()
{
	using namespace lowir;
	if (!write_text("caller.ir", caller) || !write_text("callee.ir", callee))
		return 1;
	std::string error;
	Program loaded;
	ReadStatistics work;
	if (!read_program_files(loaded, { "caller.ir", "callee.ir" }, error, &work))
	{
		write_text("error.txt", error);
		return 2;
	}
	if (!checked(loaded) || work.source_bytes != std::string(caller).size() + std::string(callee).size())
		return 3;
	std::string canonical;
	write_program(loaded, canonical);
	if (!write_text("canonical.ir", canonical))
		return 4;
	Program reparsed;
	if (!read_program_text(reparsed, canonical, "canonical.ir", error) || !checked(reparsed))
		return 5;
	std::string rewritten;
	write_program(reparsed, rewritten);
	if (rewritten != canonical)
		return 6;
	if (!invalid(std::string(callee) + "assembly_function @opaque {}\n", "prior, undefined function declaration", "assembly-error.txt"))
		return 7;
	if (!invalid(std::string(callee) +
		"function @bad() -> void { block ^entry:\n"
		"call void @sink(2, 7, 9) [argument_type=1:i32, argument_type=2:i64, argument_type=1:i32]\n"
		"return void }\n", "duplicate argument fact", "argument-error.txt"))
		return 8;
	const SymbolId id = loaded.find_symbol(loaded.names.find("caller", 6));
	auto& body = *loaded.functions[loaded.symbols[id].detail].body;
	body.argument_facts.push_back(body.argument_facts.front());
	InstId instruction = kNoId;
	const char* unordered = validate_argument_facts(loaded, body, instruction);
	if (!unordered || instruction != 0 || std::string(unordered) != "invalid or unordered argument fact instruction")
		return 9;
	Program absent;
	if (read_program_files(absent, { "missing.ir" }, error) || error != "cannot read missing.ir")
		return 10;
	return 42;
}
