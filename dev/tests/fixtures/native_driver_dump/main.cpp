// SPDX-License-Identifier: Apache-2.0
#include "driver/make_dependencies.h"
#include "driver/native_dump_output.h"
#include "driver/native_module_bmi_json.h"
#include "driver/native_output_transaction.h"
#include "lex/post_token_writer.h"
#include "sema/editor_json_bytes.h"

using namespace driver;
using cxc::support::DumpOutput;

bool provider(DumpOutput& sink)
{
	NativeModuleBmi model;
	model.module = "sample";
	model.edition = 23;
	model.typed_declarations = 1;
	NativeModuleBmiRecord symbol;
	symbol.name = "selected";
	symbol.symbol = "selected";
	symbol.file = std::string("a\0b", 3);
	symbol.result = 2;
	symbol.parameters.push_back(1);
	symbol.line = 42;
	symbol.column = 7;
	model.exports.push_back(symbol);
	NativeModuleBmiWork work{134, 1};
	return write_native_module_bmi_json(sink, model, work, "file.cpp", "file.o", "file.bmi", 101, 1);
}

bool preprocess(DumpOutput& sink)
{
	return write_dump_stream(sink, [&](std::ostream& stream) {
		PostTokenWriter output(sink);
		PostToken token{};
		token.kind = PostTokenKind::Identifier;
		token.source = {"sample", 6};
		if (!output.write_line("preproc 1") || !output.write(token) || !output.flush())
			return false;
		stream.setf(std::ios::hex, std::ios::basefield);
		const auto flags = stream.flags();
		if (!sema::editor_dump_detail::WriteStringBytes(stream, "x\0\n", 3) || stream.flags() != flags)
			return false;
		stream.put('\n');
		stream << 42;
		stream.write("a\0b", 3);
		stream.flush();
		return bool(stream);
	});
}

int main()
{
	if (!write_dump_file("report", DumpFileMode::replace, provider) ||
		!write_dump_file("report", DumpFileMode::append, provider))
		return 1;
	if (!write_dump_file("tokens", DumpFileMode::replace, preprocess))
		return 2;
	MakeDependencies options;
	options.phony = true;
	std::vector<std::string> headers;
	headers.push_back("a$#b.h");
	headers.push_back(std::string(80, 'q'));
	NativeOutputTransaction transaction("make.d");
	if (!transaction.open() || !write_dump_stream(transaction.output(), [&](std::ostream& stream) {
			write_make_rule(stream, options, "x y.o", "x y.cpp", headers);
			return bool(stream);
		}) || !transaction.commit())
		return 3;
	bool called = false;
	if (write_dump_file("missing/output", DumpFileMode::replace, [&](DumpOutput&) {
			called = true;
			return true;
		}) || called)
		return 4;
	if (write_dump_file("/dev/full", DumpFileMode::replace, provider))
		return 5;
	if (write_dump_file("rejected", DumpFileMode::replace, [](DumpOutput&) {return false;}))
		return 6;
	{
		NativeOutputTransaction failed("preserved");
		if (!failed.open() || write_dump_stream(failed.output(), [](std::ostream& stream) {
				stream << "do not publish";
				stream.setstate(std::ios::badbit);
				return true;
			}))
			return 7;
	}
#if !__STDC_HOSTED__
	FILE* readonly = std::fopen("preserved", "rb");
	if (!readonly)
		return 8;
	{
		DumpOutput borrowed(readonly);
		bool failed_twice = false;
		if (write_dump_stream(borrowed, [&](std::ostream& stream) {
				stream.write("blocked", 7);
				if (!stream.bad()) return true;
				stream.clear();
				stream.put('!');
				failed_twice = stream.bad();
				return true;
			}) || !failed_twice || borrowed.good() || borrowed.status() != cx::native::OutputStatus::io_error)
			return 9;
		bool retried = false;
		if (write_dump_stream(borrowed, [&](std::ostream&) {
				retried = true;
				return true;
			}) || retried)
			return 10;
	}
	if (std::fclose(readonly))
		return 11;
#endif
	return 42;
}
