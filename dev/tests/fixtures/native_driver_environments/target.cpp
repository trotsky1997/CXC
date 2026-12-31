// SPDX-License-Identifier: Apache-2.0
#include "driver/aarch64_environment.h"
#include "driver/wasm_environment.h"
#include "support/tool_errors.h"

namespace {
using driver::StandardIncludes;
using target_model::Target;
const char tail[] = "#define USER 42\n\0#end\n";

#if !__STDC_HOSTED__
bool rejected(bool freestanding, SourceLanguage language, Target target, StandardIncludes includes, const char* gcc)
{
	PreprocessorOptions options;
	options.cxx_freestanding = freestanding;
	options.language = language;
	std::string error;
	return !driver::add_host_environment(options, target, includes, gcc, error) && !error.empty() &&
		!options.hosted && options.builtin_declarations.empty() && options.system_include_paths.empty();
}

bool native_profile()
{
	using namespace driver;
	PreprocessorOptions options;
	options.cxx_freestanding = true;
	options.cxx_edition = 23;
	options.host_predefines = "#define HOST 1\n";
	options.command_line.assign(tail, sizeof(tail) - 1);
	StandardIncludes includes = StandardIncludes::All;
	if (!select_standard_includes("-nostdinc++", includes) || includes != StandardIncludes::COnly ||
		!select_standard_includes("-nostdinc", includes) || !select_standard_includes("-nostdinc++", includes) ||
		includes != StandardIncludes::None || select_standard_includes("-isystem", includes))
		return false;
	std::string error;
	if (!add_host_environment(options, Target::Linux, includes, "", error) || !error.empty() || options.hosted ||
		!options.host_predefines.empty() || !options.system_include_paths.empty() || options.modes.language != 23 ||
		options.builtin_declarations.find("__builtin_va_list") == std::string::npos ||
		options.builtin_declarations.find(builtin_template_declarations()) == std::string::npos)
		return false;
	configure_target_environment(options, Target::Linux, false);
	const auto& text = options.command_line;
	if (text.find("#define __GCC_ATOMIC_CHAR8_T_LOCK_FREE 2\n") == std::string::npos ||
		text.size() < sizeof(tail) ||
		text.compare(text.size() - (sizeof(tail) - 1), sizeof(tail) - 1, tail, sizeof(tail) - 1) != 0)
		return false;
	if (!rejected(false, SourceLanguage::Cxx, Target::Linux, includes, "") ||
		!rejected(true, SourceLanguage::C, Target::Linux, includes, "") ||
		!rejected(true, SourceLanguage::Cxx, Target::I386Linux, includes, "") ||
		!rejected(true, SourceLanguage::Cxx, Target::Linux, StandardIncludes::All, "") ||
		!rejected(true, SourceLanguage::Cxx, Target::Linux, includes, "/usr/lib/gcc") ||
		host_stdlib_selected("libc++") || host_stdlib_selected("libstdc++"))
		return false;
	try
	{
		host_link_command();
		return false;
	}
	catch (const InvocationError&)
	{}
	try
	{
		host_query("-dumpmachine");
		return false;
	}
	catch (const InvocationError&)
	{}
	return true;
}

bool directory_identities()
{
	// The runner supplies two directories, an alias of system and a regular file.
	PreprocessorOptions options;
	options.system_include_paths = { "system", "alias" };
	options.include_paths = { "alias", "user", "user/.", "file", "file", "missing", "missing" };
	options.quote_include_paths = { "alias", "system", "user/." };
	driver::prune_include_paths(options);
	const auto& sys = options.system_include_paths;
	const auto& user = options.include_paths;
	const auto& quote = options.quote_include_paths;
	return sys.size() == 1 && sys[0] == "system" && user.size() == 5 && user[0] == "user" &&
		user[1] == "file" && user[2] == "file" && user[3] == "missing" && user[4] == "missing" &&
		quote.size() == 1 && quote[0] == "alias";
}
#endif

bool setup(PreprocessorOptions& options, Target target, SourceLanguage language)
{
	options.target = target;
	options.language = language;
	options.command_line.assign(tail, sizeof(tail) - 1);
	options.host_predefines = "#define HOST 1\n";
	options.popcnt = true;
	options.sse_level = 1;
	if (target_model::is_wasm(target))
		driver::configure_wasm_environment(options);
	else
		driver::configure_aarch64_environment(options);
	const bool keep = target == Target::AArch64MacOS && target == native::host_target();
	const auto& text = options.command_line;
	if (!options.hosted || options.popcnt || options.sse_level || options.host_predefines.empty() == keep ||
		text.size() < sizeof(tail) ||
		text.compare(text.size() - (sizeof(tail) - 1), sizeof(tail) - 1, tail, sizeof(tail) - 1) != 0)
		return false;
	const auto& builtins = options.builtin_declarations;
	const bool cxx = language == SourceLanguage::Cxx;
	return (builtins.find("__make_integer_seq") != std::string::npos) == cxx &&
		(builtins.find("__type_pack_element") != std::string::npos) == cxx;
}
}

int main()
{
#if __STDC_HOSTED__
	PreprocessorOptions host;
	std::string error;
	if (!driver::add_host_environment(host, native::Target::Linux, StandardIncludes::None, "", error) ||
		!error.empty() || host.builtin_declarations.find(driver::builtin_template_declarations()) == std::string::npos)
		return 11;
#else
	if (!native_profile())
		return 12;
	if (!directory_identities())
		return 13;
#endif
	PreprocessorOptions arm;
	arm.strict = true;
	if (!setup(arm, Target::AArch64Linux, SourceLanguage::Cxx) ||
		arm.command_line.find("#define __aarch64__ 1\n") == std::string::npos ||
		arm.command_line.find("#define __SIZEOF_POINTER__ 8\n") == std::string::npos ||
		arm.command_line.find("__GLIBCXX_TYPE_INT_N_0") != std::string::npos)
		return 1;
	driver::add_aarch64_headers(arm, "root", "res", StandardIncludes::All);
	const auto& paths = arm.system_include_paths;
	if (paths.size() != 4 || paths[0] != "res/include" || paths[1] != "root/usr/include/aarch64-linux-gnu" ||
		paths[2] != "root/usr/include" || paths[3] != "root/include")
		return 2;
	PreprocessorOptions apple;
	if (!setup(apple, Target::AArch64MacOS, SourceLanguage::C) ||
		apple.builtin_declarations != "typedef char* __builtin_va_list;\n" ||
		apple.command_line.find("#undef __linux__\n") == std::string::npos)
		return 3;
	driver::add_aarch64_headers(apple, "root", "res", StandardIncludes::None);
	if (!apple.system_include_paths.empty())
		return 4;
	PreprocessorOptions wasi;
	if (!setup(wasi, Target::Wasi, SourceLanguage::C) ||
		wasi.command_line.find("#define __wasi__ 1\n") == std::string::npos ||
		wasi.command_line.find("#define __wasm_exception_handling__ 1\n") == std::string::npos)
		return 5;
	driver::add_wasm_headers(wasi, "root", "res", StandardIncludes::All);
	if (wasi.system_include_paths.size() != 3 || wasi.system_include_paths[0] != "res/include")
		return 6;
	PreprocessorOptions wasm;
	wasm.modes.exceptions = false;
	if (!setup(wasm, Target::Wasm64, SourceLanguage::Cxx) ||
		wasm.command_line.find("#define __wasm64__ 1\n") == std::string::npos ||
		wasm.command_line.find("__wasm32__") != std::string::npos)
		return 7;
	driver::add_wasm_headers(wasm, "root", "res", StandardIncludes::All);
	if (wasm.system_include_paths.size() != 6 ||
		wasm.system_include_paths[0] != "root/include/wasm32-wasip1/noeh/c++/v1")
		return 8;
	PreprocessorOptions em;
	if (!setup(em, Target::Emscripten, SourceLanguage::Cxx) ||
		em.command_line.find("#define __EMSCRIPTEN__ 1\n") == std::string::npos ||
		em.command_line.find("__wasi__") != std::string::npos)
		return 9;
	driver::add_wasm_headers(em, "root", "res", StandardIncludes::All);
	if (em.system_include_paths.size() != 3 || em.system_include_paths[0] != "root/include/c++/v1")
		return 10;
	return 42;
}
