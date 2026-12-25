#include "sema/string_literals.h"
#include <cassert>
#include <cstring>
int main() {
	auto render = [](const char* s) {
		TokenSpelling spelling{s, static_cast<uint32_t>(std::strlen(s))};
		return sema::StaticAssertionDiagnostic(&spelling);
	};
	assert(sema::StaticAssertionDiagnostic(nullptr) == "static assertion failed");
	assert(render("\"\"") == "static assertion failed");
	assert(render("\"index \" \"range\"") == "static assertion failed: index range");
	assert(render("\"a\\0b\\n\"") == "static assertion failed: a\\x00b\\x0a");
	assert(render("\"温度\"") == "static assertion failed: 温度");
	assert(render("\"\\xff\"") == "static assertion failed: \\xff");
}
