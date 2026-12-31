// SPDX-License-Identifier: Apache-2.0
#include "wasm/object_reader.h"
#include "wasm/encoder.h"

#include <cassert>
#include <cstdio>

namespace {

using namespace wasm;

bool rejects(const Bytes& bytes)
{
	try
	{
		Object object;
		read_object_bytes(bytes, object);
		return false;
	}
	catch (const WasmError&)
	{
		return true;
	}
}

} // namespace

int main()
{
	using namespace wasm;
	Function body;
	body.emit(Op::I32Const, { 42 });
	body.emit(Op::End);
	Bytes code;
	encode_function(body, code);
	const std::vector<uint8_t> expected{ 4, 0, 0x41, 42, 0x0b };
	assert(code.data == expected);

	Object object;
	Signature signature;
	signature.results.push_back(ValueType::I32);
	object.types.push_back(signature);
	ObjectFunction function;
	function.name = "answer";
	function.code.bytes.data.assign(code.data.begin() + 1, code.data.end());
	object.functions.push_back(function);
	ObjectSymbol symbol;
	symbol.name = function.name;
	object.symbols.push_back(symbol);
	Bytes bytes;
	write_object(object, bytes);
	Object decoded;
	read_object_bytes(bytes, decoded);
	assert(decoded.types == object.types);
	assert(decoded.functions.size() == 1 && decoded.functions[0].type == 0);
	assert(decoded.functions[0].code.bytes.data == function.code.bytes.data);
	assert(decoded.symbols.size() == 1 && decoded.symbols[0].name == "answer");

	Bytes again;
	write_object(decoded, again);
	assert(again.data == bytes.data);
	Bytes bad = bytes;
	bad.data[0] = 1;
	assert(rejects(bad));
	bad = bytes;
	bad.data.pop_back();
	assert(rejects(bad));
	object.types[0].results[0] = ValueType::I64;
	Bytes inconsistent;
	write_object(object, inconsistent);
	assert(rejects(inconsistent));
	for (auto value : bytes.data)
		std::printf("%02x", static_cast<unsigned>(value));
	std::printf("\n");
}
