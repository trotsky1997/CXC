// Student-facing scaffold for the PA5+ `cppgm` binary.

#include "driver/host_environment.h"
#include "driver/native_output_transaction.h"
#include "driver/editor_facts_output.h"
#include "gpu_compile/native_compile_facts.hpp"
#include "driver/cli_value_options.h"
#include "driver/source_macro_prefix.h"
#include "driver/host_link.h"
#include "driver/aarch64_environment.h"
#include "driver/wasm_environment.h"
#include "driver/wasm_link_options.h"
#include "driver/toolchain.h"
#include "lower/program_lowering.h"
#include "lowir/text_writer.h"
#include "lowir/validator.h"
#include "opt/optimizer.h"
#include "sema/analyzer.h"
#include "sema/semantic_dump.h"
#include "sema/semantics_dump.h"
#include "sema/editor_facts_dump.h"
#include "support/internal_error.h"
#include "support/byte_output.h"
#include "support/telemetry.h"
#include "support/tool_errors.h"
#include "support/tool_help_text.h"
#include "syntax/ast_printer.h"
#include "syntax/module_intent_printer.h"
#include "syntax/syntax_unit.h"

#include "support/phase_clock.h"
#include <cstdlib>
#include "support/source_timestamp.h"
#if CPPGM_TELEMETRY_ENABLED
#include "support/peak_rss.h"
#endif
#include "support/cppgm_counted_io.h"
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

namespace {

namespace dump_bytes=cxc::support::byte_output;

// The original cppgm CLI reports success (0), ordinary failure (1),
// and separately the existing internal compiler error exit status.
// This tool-owned process contract does not require C library macros.
constexpr int kToolExitSuccess=0;
constexpr int kToolExitFailure=1;

enum class EmitMode
{
	None,
	Ast,
	Types,
	Semantics,
	EditorFacts,
	LowIR,
};

enum class DriverMode
{
	Query,
	Preprocess,
	Compile,
	Link,
};

struct DriverInvocation
{
	DriverMode mode;
	size_t query_index = 0;

	DriverInvocation() : mode(DriverMode::Link) {}
};

vector<string> collect_args(int argc, char** argv)
{
	vector<string> args;
	for (int i = 1; i < argc; ++i)
	{
		args.push_back(argv[i]);
	}
	return args;
}

bool has_arg(const vector<string>& args, const string& needle)
{
	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == "--") break;
		if (driver::takes_value(args[i])) { if (i + 1 < args.size()) ++i; continue; }
		if (args[i] == needle)
		{
			return true;
		}
	}
	return false;
}

bool has_help_arg(const vector<string>& args)
{
	return has_arg(args, "--help") || has_arg(args, "-h");
}

bool starts_with(const string& value, const string& prefix)
{
	return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
}

bool ends_with(const string& value, const string& suffix)
{
	return value.size() >= suffix.size() && value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool is_query_driver_flag(const string& arg)
{
	return arg == "--version" || arg == "-v" || arg == "-dumpmachine" || arg == "-dumpversion" ||
		arg == "-print-search-dirs" || starts_with(arg, "-print-file-name=");
}

bool is_optimization_flag(const string& arg)
{
	return starts_with(arg, "-O");
}

bool is_debug_info_flag(const string& arg)
{
	return arg == "-g0" || arg == "-gline-tables-only" || arg == "-g" || starts_with(arg, "-g");
}

bool is_benign_driver_flag(const string& arg)
{
	return arg == "-Wall" || arg == "-Winvalid-offsetof" || arg == "-pipe" || arg == "-w" || arg == "-pg" ||
		arg == "-pedantic" || arg == "-pedantic-errors" || starts_with(arg, "-W") || starts_with(arg, "-f") ||
		starts_with(arg, "-m") || starts_with(arg, "-std=");
}

void consume_required_option_argument(
	const vector<string>& args, size_t& i, const string& option, const string& expected)
{
	if (i + 1 >= args.size())
	{
		throw InvocationError("missing " + expected + " after " + option);
	}
	++i;
}

bool consume_joined_or_separate_option(
	const vector<string>& args, size_t& i, const string& option, const string& expected)
{
	if (args[i] == option)
	{
		consume_required_option_argument(args, i, option, expected);
		return true;
	}
	if (starts_with(args[i], option) && args[i].size() > option.size())
	{
		return true;
	}
	return false;
}

int run_not_implemented_batch_mode()
{
	return dump_bytes::not_implemented_batch(stdin,dump_bytes::stdout_sink()) ? kToolExitSuccess : kToolExitFailure;
}

void consume_emit_flag(vector<string>& args, const string& flag, EmitMode value, EmitMode& out)
{
	vector<string> kept;
	bool found = false;
	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == "--")
		{
			kept.insert(kept.end(), args.begin() + i, args.end());
			break;
		}
		if (driver::takes_value(args[i]))
		{
			kept.push_back(args[i]);
			if (i + 1 < args.size()) kept.push_back(args[++i]);
			continue;
		}
		if (args[i] == flag)
		{
			found = true;
			continue;
		}
		kept.push_back(args[i]);
	}

	if (!found)
	{
		return;
	}

	if (out != EmitMode::None)
	{
		throw InvocationError("multiple --emit-* options provided");
	}
	out = value;
	args.swap(kept);
}

EmitMode parse_emit_mode(vector<string>& args)
{
	EmitMode mode = EmitMode::None;
	consume_emit_flag(args, "--emit-ast", EmitMode::Ast, mode);
	consume_emit_flag(args, "--emit-types", EmitMode::Types, mode);
	consume_emit_flag(args, "--emit-semantics", EmitMode::Semantics, mode);
	consume_emit_flag(args, "--emit-editor-facts", EmitMode::EditorFacts, mode);
	consume_emit_flag(args, "--emit-lowir", EmitMode::LowIR, mode);
	return mode;
}

struct SourceOutputInvocation
{
	native::Target target = native::host_target();
	string outfile;
	string standard;
	string language;
	string sysroot;
	string resource_directory;
	vector<string> inputs;
	// `--hosted`: the host environment -c uses (include paths, predefined
	// macros, builtin declarations, hosted analysis), so a hosted source's
	// views are those of the program -c compiles (--emit-lowir's LowIR view
	// always preprocesses so; the object half's program is -c's, see
	// run_emit_lowir_mode). `-I`, `-D` and `-U` as the driver takes them.
	bool hosted = false;
	driver::StandardIncludes includes = driver::StandardIncludes::All;
	string gcc_install_dir;
	int plain_char_unsigned = -1;
	bool short_wchar = false;
	bool popcnt = false;
	bool popcnt_explicit = false;
	uint8_t sse_level = 0;
	unsigned pic_level = 0;
	unsigned pie_level = 0;
	bool strict_aliasing = true;
	bool zero_automatic_variables = false;
	driver::FloatContract float_contract = driver::FloatContract::Off;
	ExtensionWarnings extension_warnings = ExtensionWarnings::Disabled;
	bool warn_system_headers = false;
	SourceLexOptions source_lex;
	bool ms_anonymous_structs = false;
	driver::SourceExceptions exceptions = driver::SourceExceptions::Default;
	driver::CEnvironment c_environment = driver::CEnvironment::TargetDefault;
	bool rtti = true;
	vector<string> include_paths;
	vector<string> quote_include_paths;
	vector<string> embed_paths;
	vector<string> system_include_paths;
	string command_line;
	bool wasm_atomics = true;
	bool wasm_atomics_explicit = false;
	// --emit-lowir -O<n>: the optimizer's level and limits.
	opt::OptimizerOptions optimizer;
	// A debug-information level (-g0, -gline-tables-only, ...) was stated,
	// and the last asks for debug information.
	bool debug_level = false;
	bool debug_info = false;
	bool debug_types = false;
	bool debug_optimization = false;
	bool optimize_size = false;
	uint64_t constexpr_step_limit = sema::Analyzer::default_constexpr_step_limit;
};

// -O<level> as GCC reads it (see driver/toolchain.cpp); -1 for another
// option.
int optimization_level(const string& arg)
{
	if (!starts_with(arg, "-O"))
	{
		return -1;
	}
	const string level = arg.substr(2);
	if (level.empty() || level == "g")
	{
		return 1;
	}
	if (level == "s" || level == "z")
	{
		return 2;
	}
	if (level == "fast")
	{
		return 3;
	}
	for (size_t i = 0; i < level.size(); ++i)
	{
		if (level[i] < '0' || level[i] > '9')
		{
			throw InvocationError("unsupported option: " + arg);
		}
	}
	return level.size() > 1 || level[0] > '3' ? 3 : level[0] - '0';
}

SourceOutputInvocation parse_source_output_invocation(const vector<string>& args, bool allow_lowir_options,
	bool stdout_by_default = false, bool allow_constexpr_limit = false)
{
	bool explicit_outfile = false;
	string forced_includes;
	SourceOutputInvocation invocation;
	vector<string>& inputs = invocation.inputs;

	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == "--target" || starts_with(args[i], "--target="))
		{
			string target;
			if (args[i] == "--target")
			{
				consume_required_option_argument(args, i, "--target", "target");
				target = args[i];
			}
			else
				target = args[i].substr(9);
			if (!native::parse_target(target, invocation.target))
				throw InvocationError("unsupported target: " + target);
			continue;
		}
		if (args[i] == "-o")
		{
			consume_required_option_argument(args, i, "-o", "output file");
			invocation.outfile = args[i];
			explicit_outfile = true;
			continue;
		}
		if (args[i] == "-x")
		{
			consume_required_option_argument(args, i, "-x", "language");
			invocation.language = args[i];
			if (invocation.language != "c" && invocation.language != "c++")
				throw InvocationError("unsupported language: " + invocation.language);
			continue;
		}
		if (args[i] == "-std" || starts_with(args[i], "-std="))
		{
			if (args[i] == "-std")
			{
				consume_required_option_argument(args, i, "-std", "language standard");
				invocation.standard = args[i];
			}
			else
				invocation.standard = args[i].substr(5);
			continue;
		}
		if (driver::diagnostic_option(args[i], invocation.extension_warnings, invocation.warn_system_headers) ||
			driver::source_lex_option(args[i], invocation.source_lex))
			continue;
		if (driver::c_environment_option(args[i], invocation.c_environment) ||
			driver::ms_anonymous_structs_option(args[i], invocation.ms_anonymous_structs))
			continue;
		if (args[i] == "-matomics" || args[i] == "-mno-atomics")
		{
			invocation.wasm_atomics = args[i] == "-matomics";
			invocation.wasm_atomics_explicit = true;
			continue;
		}
		if (args[i] == "--hosted")
		{
			invocation.hosted = true;
			continue;
		}
		if (args[i] == "--sysroot" || starts_with(args[i], "--sysroot=") || args[i] == "-resource-dir" ||
			starts_with(args[i], "-resource-dir="))
		{
			const bool root = starts_with(args[i], "--sysroot");
			const size_t equal = args[i].find('=');
			string directory;
			if (equal == string::npos)
			{
				consume_required_option_argument(args, i, args[i], "directory");
				directory = args[i];
			}
			else
				directory = args[i].substr(equal + 1);
			if (directory.empty())
				throw InvocationError("empty target directory");
			(root ? invocation.sysroot : invocation.resource_directory) = directory;
			continue;
		}
		if (args[i] == "-fPIC" || args[i] == "-fpic" || args[i] == "-fPIE" || args[i] == "-fpie")
		{
			invocation.pic_level = args[i] == "-fPIC" || args[i] == "-fPIE" ? 2 : 1;
			invocation.pie_level = args[i] == "-fPIE" || args[i] == "-fpie" ? invocation.pic_level : 0;
			continue;
		}
		if (args[i] == "-fno-PIC" || args[i] == "-fno-pic" || args[i] == "-fno-PIE" || args[i] == "-fno-pie")
		{
			invocation.pic_level = invocation.pie_level = 0;
			continue;
		}
		if (args[i] == "-fno-exceptions" || args[i] == "-fexceptions")
		{
			invocation.exceptions = args[i] == "-fexceptions" ? driver::SourceExceptions::Enabled
															  : driver::SourceExceptions::Disabled;
			continue;
		}
		if (args[i] == "-fno-rtti" || args[i] == "-frtti")
		{
			invocation.rtti = args[i] == "-frtti";
			continue;
		}
		if (driver::trivial_auto_var_init_option(args[i], invocation.zero_automatic_variables))
			continue;
		if (allow_constexpr_limit && starts_with(args[i], "-fconstexpr-ops-limit="))
		{
			const string value = args[i].substr(sizeof("-fconstexpr-ops-limit=") - 1);
			uint64_t limit = 0;
			if (value.empty()) throw InvocationError("missing operation limit in " + args[i]);
			for (char c : value) {
				const unsigned digit = static_cast<unsigned>(c - '0');
				if (digit > 9 || limit > (UINT64_MAX - digit) / 10)
					throw InvocationError("invalid operation limit in " + args[i]);
				limit = limit * 10 + digit;
			}
			invocation.constexpr_step_limit = limit;
			continue;
		}
		if (args[i] == "-fno-strict-aliasing" || args[i] == "-fstrict-aliasing")
		{
			invocation.strict_aliasing = args[i] == "-fstrict-aliasing";
			continue;
		}
		if (args[i] == "-mpopcnt" || args[i] == "-mno-popcnt")
		{
			invocation.popcnt = args[i] == "-mpopcnt";
			invocation.popcnt_explicit = true;
			continue;
		}
		if (driver::sse_option(args[i], invocation.sse_level))
			continue;
		if (allow_lowir_options &&
			(driver::float_contract_option(args[i], invocation.float_contract) || driver::fixed_x18_option(args[i]) ||
				args[i] == "-mgeneral-regs-only"))
			continue;
		if (args[i] == "-funsigned-char" || args[i] == "-fno-signed-char" || args[i] == "-fsigned-char" ||
			args[i] == "-fno-unsigned-char")
		{
			invocation.plain_char_unsigned = args[i] == "-funsigned-char" || args[i] == "-fno-signed-char";
			continue;
		}
		if (args[i] == "-fshort-wchar" || args[i] == "-fno-short-wchar")
		{
			invocation.short_wchar = args[i] == "-fshort-wchar";
			continue;
		}
		const size_t option = i;
		if (driver::select_standard_includes(args[i], invocation.includes))
			continue;
		if (starts_with(args[i], "--gcc-install-dir="))
		{
			invocation.gcc_install_dir = args[i].substr(args[i].find('=') + 1);
			continue;
		}
		if (args[i] == "-include")
		{
			consume_required_option_argument(args, i, "-include", "file");
			forced_includes += "#include \"" + args[i] + "\"\n";
			continue;
		}
		if (consume_joined_or_separate_option(args, i, "-I", "path"))
		{
			invocation.include_paths.push_back(i == option ? args[i].substr(2) : args[i]);
			continue;
		}
		if (consume_joined_or_separate_option(args, i, "-iquote", "path"))
		{
			invocation.quote_include_paths.push_back(i == option ? args[i].substr(7) : args[i]);
			continue;
		}
		if (driver::embed_directory_option(args[i], &invocation.embed_paths))
			continue;
		if (consume_joined_or_separate_option(args, i, "-isystem", "path"))
		{
			invocation.system_include_paths.push_back(i == option ? args[i].substr(8) : args[i]);
			continue;
		}
		if (consume_joined_or_separate_option(args, i, "-D", "macro definition"))
		{
			const string value = i == option ? args[i].substr(2) : args[i];
			const size_t equals = value.find('=');
			invocation.command_line += "#define " +
				(equals == string::npos ? value + " 1" : value.substr(0, equals) + " " + value.substr(equals + 1)) +
				"\n";
			continue;
		}
		if (consume_joined_or_separate_option(args, i, "-U", "macro name"))
		{
			invocation.command_line += "#undef " + (i == option ? args[i].substr(2) : args[i]) + "\n";
			continue;
		}
		if (allow_lowir_options && is_optimization_flag(args[i]))
		{
			invocation.optimizer.level = optimization_level(args[i]);
			invocation.optimize_size = args[i] == "-Os" || args[i] == "-Oz";
			invocation.optimizer.minimize_size = args[i] == "-Oz";
			invocation.debug_optimization = args[i] == "-Og";
			continue;
		}
		if (args[i] == "-fno-inline" || args[i] == "-finline")
		{
			invocation.optimizer.optional_inlining = args[i] == "-finline";
			continue;
		}
		if (allow_lowir_options && args[i] == "--inline-limit")
		{
			consume_required_option_argument(args, i, "--inline-limit", "limit");
			if (!opt::parse_inline_limit(args[i], invocation.optimizer.limits))
			{
				throw InvocationError("invalid --inline-limit: " + args[i]);
			}
			continue;
		}
		if (allow_lowir_options && is_debug_info_flag(args[i]))
		{
			invocation.debug_level = true;
			const int request = driver::debug_info_request(args[i]);
			if (request >= 0)
			{
				invocation.debug_info = request != 0;
				invocation.debug_types = driver::debug_type_request(args[i]) != 0;
			}
			continue;
		}
		if (allow_lowir_options && (args[i] == "--witness" || args[i] == "--witness-debug"))
		{
			consume_required_option_argument(args, i, args[i], "output file");
			continue;
		}
		if (args[i] == "-c" || args[i] == "-E" || is_query_driver_flag(args[i]))
		{
			throw InvocationError("invalid usage");
		}
		if (starts_with(args[i], "-"))
		{
			throw InvocationError("unsupported option in emit mode: " + args[i]);
		}
		inputs.push_back(args[i]);
	}

	if ((!explicit_outfile && !stdout_by_default) || inputs.empty())
	{
		throw InvocationError("invalid usage");
	}
	if (!explicit_outfile && stdout_by_default) invocation.outfile.clear();
	// Like -c, read forced headers after all command-line macro changes.
	invocation.command_line += forced_includes;
	if (!invocation.popcnt_explicit)
		invocation.popcnt = invocation.sse_level >= 4;
	// Keep source views and object compilation on the same header paths.
	if (target_model::is_darwin(invocation.target) && invocation.pic_level == 0)
		invocation.pic_level = 2;
	driver::prepend_source_macros(invocation.command_line,invocation.optimizer.level,
		invocation.optimizer.optional_inlining,invocation.optimize_size,invocation.pic_level,invocation.pie_level);
	if (invocation.debug_optimization && invocation.debug_types)
		invocation.optimizer.level = 0;
	return invocation;
}

bool consume_preprocess_option(const vector<string>& args, size_t& i)
{
	if (consume_joined_or_separate_option(args, i, "-D", "macro definition"))
	{
		return true;
	}
	if (consume_joined_or_separate_option(args, i, "-U", "macro name"))
	{
		return true;
	}
	if (args[i] == "-include")
	{
		consume_required_option_argument(args, i, "-include", "file");
		return true;
	}
	if (args[i] == "-nostdinc" || args[i] == "-nostdinc++" || starts_with(args[i], "--gcc-install-dir="))
	{
		return true;
	}
	if (args[i] == "-x")
	{
		consume_required_option_argument(args, i, "-x", "language");
		return true;
	}
	return false;
}

bool consume_search_option(const vector<string>& args, size_t& i)
{
	if (driver::embed_directory_option(args[i]))
		return true;
	if (consume_joined_or_separate_option(args, i, "-I", "path"))
	{
		return true;
	}
	if (consume_joined_or_separate_option(args, i, "-isystem", "path") ||
		consume_joined_or_separate_option(args, i, "-iquote", "path"))
	{
		return true;
	}
	if (consume_joined_or_separate_option(args, i, "-L", "path"))
	{
		return true;
	}
	if (consume_joined_or_separate_option(args, i, "-l", "library name"))
	{
		return true;
	}
	return false;
}

bool consume_dependency_option(const vector<string>& args, size_t& i)
{
	if (args[i] == "-M" || args[i] == "-MM" || args[i] == "-MMD" || args[i] == "-MD" || args[i] == "-MP")
	{
		return true;
	}
	if (consume_joined_or_separate_option(args, i, "-MF", "depfile path"))
	{
		return true;
	}
	if (consume_joined_or_separate_option(args, i, "-MT", "target"))
	{
		return true;
	}
	if (consume_joined_or_separate_option(args, i, "-MQ", "target"))
	{
		return true;
	}
	return false;
}

bool consume_toolchain_option(const vector<string>& args, size_t& i)
{
	if (starts_with(args[i], "--compile-device=") || starts_with(args[i], "--emit-link-facts=") ||
        starts_with(args[i],"--native-shared-library=") || starts_with(args[i],"--native-library-path=") ||
        starts_with(args[i],"--strict-provider=") || starts_with(args[i],"--strict-provider-dir=") ||
		args[i]=="--strict-program" || starts_with(args[i],"--strict-module-program=") || starts_with(args[i],"--ownership-facts=") || starts_with(args[i], "--emit-compile-facts=") || starts_with(args[i], "--emit-program-facts=") || starts_with(args[i], "--module-provider=") ||
        args[i]=="--module-ordinary" || starts_with(args[i],"--module-recheck-private=") || starts_with(args[i],"--module-recheck-facts=") || starts_with(args[i], "--module-query-facts=") || starts_with(args[i], "--module-bmi=") || starts_with(args[i], "--module-facts=") ||
        starts_with(args[i],"--module-batch=") || starts_with(args[i],"--module-batch-facts=") ||
        starts_with(args[i], "--module-import=") || starts_with(args[i], "--module-import-facts=") ||
        starts_with(args[i], "--impact-facts=") || starts_with(args[i], "--typed-facts=") || starts_with(args[i], "--diagnostic-facts=") || starts_with(args[i],"--native-include-trace=") || starts_with(args[i],"--native-header-batch=") || args[i]=="--native-analysis-completion" || starts_with(args[i],"--native-analysis-facts=") || starts_with(args[i],"--dependency-facts=") || starts_with(args[i],"--cpp2-facts=") || starts_with(args[i],"--sdk-component="))
		return true;
	if (args[i] == "-trigraphs" || args[i] == "--trigraphs")
		return true;
	backend::WasmLinkOptions link_options;
	if (driver::parse_wasm_link_option(args, i, link_options))
		return true;
	if (driver::parse_host_link_option(args, i, 0))
		return true;
	if (args[i] == "--sysroot" || args[i] == "-resource-dir")
	{
		consume_required_option_argument(args, i, args[i], "directory");
		return true;
	}
	if (starts_with(args[i], "--sysroot=") || starts_with(args[i], "-resource-dir=") || args[i] == "-nostdlib" ||
		args[i] == "-nodefaultlibs" || args[i] == "-nostartfiles" || args[i] == "-matomics" ||
		args[i] == "-mno-atomics")
		return true;
	if (args[i] == "--export")
	{
		consume_required_option_argument(args, i, "--export", "export name");
		return true;
	}
	if (starts_with(args[i], "--export="))
	{
		if (args[i].size() == 9)
			throw InvocationError("missing export name");
		return true;
	}
	if (is_debug_info_flag(args[i]))
	{
		return true;
	}
	if (is_optimization_flag(args[i]))
	{
		return true;
	}
	// The optimizer's limits (driver/toolchain.cpp parses the value).
	if (args[i] == "--inline-limit")
	{
		consume_required_option_argument(args, i, "--inline-limit", "limit");
		return true;
	}
	if (args[i] == "--target")
	{
		consume_required_option_argument(args, i, "--target", "target");
		return true;
	}
	if (starts_with(args[i], "--target="))
	{
		if (args[i].size() == string("--target=").size())
		{
			throw InvocationError("missing target after --target");
		}
		return true;
	}
	if (args[i] == "-std")
	{
		consume_required_option_argument(args, i, "-std", "language standard");
		return true;
	}
	if (args[i] == "-stdlib")
	{
		consume_required_option_argument(args, i, "-stdlib", "standard library name");
		return true;
	}
	if (starts_with(args[i], "-stdlib="))
	{
		return true;
	}
	// -pthread: _REENTRANT for the preprocessor (driver/toolchain.cpp).
	if (args[i] == "-pthread")
	{
		return true;
	}
	return false;
}

DriverInvocation parse_driver_invocation(const vector<string>& args)
{
	if (args.empty())
	{
		throw InvocationError("invalid usage");
	}

	DriverInvocation invocation;
	const size_t first = args.size() == 2 && args[0] == "-fintegrated-as" ? 1 : 0;
	if (is_query_driver_flag(args[first]))
	{
		if (args.size() != 1 && first == 0 && !(args.size() == 2 && args[1] == "-fintegrated-as"))
		{
			throw InvocationError("query flag must be used as a direct invocation");
		}
		invocation.mode = DriverMode::Query;
		invocation.query_index = first;
		return invocation;
	}

	bool compile_only = false;
	bool preprocess_only = false;
	bool explicit_outfile = false;
	bool lto = false;
    bool strict_program=false,module_batch=false;
	vector<string> inputs;

	for (size_t i = 0; i < args.size(); ++i)
	{
		if (is_query_driver_flag(args[i]))
		{
			throw InvocationError("query flag must be used as a direct invocation");
		}
		// -S (only with -emit-lowir, which the toolchain checks) compiles
		// as -c does and writes the program as LowIR text.
		if (args[i] == "-c" || args[i] == "-S")
		{
			compile_only = true;
			continue;
		}
		if (args[i] == "-emit-lowir" || args[i] == "-fno-lowir-passes" || args[i] == "-flowir-passes")
		{
			continue;
		}
		if (args[i] == "--stats" || args[i] == "--stats-header" || args[i] == "--stats-functions" || args[i].compare(0, 15, "--verify-passes") == 0)
		{
			continue;
		}
		if (args[i] == "-dM" || args[i] == "-H" || args[i] == "-P" || args[i] == "-C")
			continue;
		if (args[i] == "-E")
		{
			preprocess_only = true;
			continue;
		}
		if (args[i] == "-o")
		{
			consume_required_option_argument(args, i, "-o", "output file");
			explicit_outfile = true;
			continue;
		}
        if(args[i]=="--strict-program") {strict_program=true;continue;}
        if(starts_with(args[i],"--strict-module-program=")){strict_program=true;module_batch=true;continue;}
        if(starts_with(args[i],"--module-batch=")||starts_with(args[i],"--module-batch-facts=")){module_batch=true;continue;}
		if (args[i] == "-flto=full" || args[i] == "-flto" || args[i] == "-fno-lto")
		{
			lto = args[i] != "-fno-lto";
			continue;
		}
		if (consume_preprocess_option(args, i) || consume_search_option(args, i) ||
			consume_dependency_option(args, i) || consume_toolchain_option(args, i) || is_benign_driver_flag(args[i]))
		{
			continue;
		}
		if (args[i] != "-" && starts_with(args[i], "-"))
		{
			throw InvocationError("unsupported driver option: " + args[i]);
		}
		inputs.push_back(args[i]);
	}

	if (compile_only && preprocess_only)
	{
		throw InvocationError("cannot combine -c and -E");
	}
	if (inputs.empty()&&!module_batch)
	{
		throw InvocationError("invalid usage");
	}
	if ((preprocess_only || (compile_only && !lto && !strict_program)) && explicit_outfile && inputs.size() != 1)
	{
		throw InvocationError("cannot specify -o when generating multiple output files");
	}

	invocation.mode = preprocess_only ? DriverMode::Preprocess : compile_only ? DriverMode::Compile : DriverMode::Link;
	return invocation;
}

// __DATE__ and __TIME__ from one actual UTC realtime capture per run.
PreprocessorOptions source_preprocessor_options()
{
	PreprocessorOptions options;
	const auto stamp=cxc::support::source_stamp_now();
	options.date = stamp.date;
	options.time = stamp.time;
	options.author = "Vish Abrams";
	options.literals = NumberDialect::Gnu;
	return options;
}

// The host environment of an emit mode: the driver's (driver/host_environment.h).
void add_host_environment(PreprocessorOptions& options, const SourceOutputInvocation& invocation)
{
	string error;
	if (!driver::add_host_environment(
			options, invocation.target, invocation.includes, invocation.gcc_install_dir, error))
		throw InvocationError(error);
}

PreprocessorOptions source_preprocessor_options(
	const SourceOutputInvocation& invocation, const PreprocessorOptions& base, bool inferred_c)
{
	PreprocessorOptions options = base;
	options.include_paths = invocation.include_paths;
	options.quote_include_paths = invocation.quote_include_paths;
	options.embed_paths = invocation.embed_paths;
	options.system_include_paths = invocation.system_include_paths;
	options.command_line = invocation.command_line;
	options.extension_warnings = invocation.extension_warnings;
	options.warn_system_headers = invocation.warn_system_headers;
	options.source_lex = invocation.source_lex;
	options.ms_anonymous_structs = invocation.ms_anonymous_structs;
	options.c_contract_by_default = invocation.float_contract == driver::FloatContract::Scoped;
	driver::configure_source_language(
		invocation.language, invocation.standard, invocation.exceptions, options, inferred_c);
	driver::configure_c_environment(options, invocation.target, invocation.c_environment);
	options.plain_char_unsigned = invocation.plain_char_unsigned < 0 ? invocation.target == native::Target::AArch64Linux
																	 : invocation.plain_char_unsigned != 0;
	options.short_wchar = invocation.short_wchar;
	options.popcnt = invocation.popcnt;
	options.modes.rtti = invocation.rtti;
	options.sse_level = invocation.sse_level;
	if (invocation.hosted)
		add_host_environment(options, invocation);
	driver::configure_target_environment(options, invocation.target, invocation.wasm_atomics);
	if (!target_model::is_wasm(invocation.target) && invocation.wasm_atomics_explicit && invocation.wasm_atomics)
		throw InvocationError("-matomics requires a Wasm target");
	if (target_model::is_wasm(invocation.target))
	{
		driver::add_wasm_headers(options, invocation.sysroot, invocation.resource_directory, invocation.includes);
	}
	else if (target_model::is_aarch64(invocation.target))
	{
		driver::add_aarch64_headers(options, invocation.sysroot, invocation.resource_directory, invocation.includes);
	}
	else if (!invocation.sysroot.empty() || !invocation.resource_directory.empty())
		throw InvocationError("target header directories currently require a Wasm target");
	if (!options.quote_include_paths.empty())
		driver::prune_include_paths(options);
	return options;
}

class SourcePreprocessors
{
public:
	explicit SourcePreprocessors(const SourceOutputInvocation& invocation)
		: invocation_(invocation), infer_language_(invocation.language.empty() && invocation.standard.empty()),
		  first_c_(infer_language_ && driver::c_source_filename(invocation.inputs.front())),
		  base_(source_preprocessor_options()), first_(source_preprocessor_options(invocation, base_, first_c_))
	{}

	const PreprocessorOptions& for_input(const string& path)
	{
		const bool inferred_c = infer_language_ && driver::c_source_filename(path);
		if (inferred_c == first_c_)
			return first_;
		if (!alternate_)
			alternate_.reset(new PreprocessorOptions(source_preprocessor_options(invocation_, base_, inferred_c)));
		return *alternate_;
	}

private:
	const SourceOutputInvocation& invocation_;
	bool infer_language_;
	bool first_c_;
	PreprocessorOptions base_;
	PreprocessorOptions first_;
	unique_ptr<PreprocessorOptions> alternate_;
};

using cxc::support::phase_now;
using cxc::support::milliseconds_since;
using cxc::support::PhaseMark;

// `--stats` (spec section 9): one line of work counters, phase times and
// the process's peak RSS so far per translation unit, on standard error.
void report_ast_stats(const string& path, const syntax::SyntaxUnit& unit, double parse_ms, double print_ms)
{
#if CPPGM_TELEMETRY_ENABLED
	const syntax::ParserCounters parser = unit.counters();
	const PreprocessorCounters preprocessor = unit.preprocessor_counters();
	const auto peak_rss=cxc::support::peak_rss_kib();
	dump_bytes::write_report_line(dump_bytes::stderr_sink(),
		"cppgm stats ", path, ": source_bytes=", preprocessor.source_bytes,
		" pp_tokens=", preprocessor.source_tokens, " invocations=", preprocessor.expansion.invocations,
		" tokens=", parser.tokens, " peak_window=", parser.peak_window,
		" checkpoints=", parser.checkpoints, " rewinds=", parser.rewinds,
		" deferred_bodies=", parser.deferred_bodies, " deferred_tokens=", parser.deferred_tokens,
		" deferred_lambdas=", parser.deferred_lambdas, " peak_run_bytes=", parser.peak_run_bytes,
		" lookups=", parser.lookups, " bindings=", parser.bindings,
		" kept_searches=", parser.kept_searches, " peak_nesting=", parser.peak_nesting,
		" syntax_arena_bytes=", parser.arena_bytes, " spelling_bytes=", unit.spelling_bytes(),
		" pp_arena_bytes=", preprocessor.arena_bytes, " parse_ms=", dump_bytes::PhaseMilliseconds{parse_ms},
		" print_ms=", dump_bytes::PhaseMilliseconds{print_ms}, " peak_rss_kb=", peak_rss);
#endif
}

// --emit-ast: each source file is a translation unit, parsed and dumped in
// command-line order. Any preprocessing, lexical or syntax error
// fails the whole run.
int run_emit_ast_mode(vector<string> args)
{
	bool stats = false;
	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == "--stats")
		{
			stats = true;
			args.erase(args.begin() + i);
			break;
		}
	}
	const SourceOutputInvocation invocation = parse_source_output_invocation(args, false);
	SourcePreprocessors preprocessors(invocation);
	const auto aliases_output = [&](const string& path) {
		return cxc::gpu_compile::same_compile_facts_path(invocation.outfile, path);
	};
	for (const auto& path : invocation.inputs)
		if (aliases_output(path))
		{
			dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: AST output aliases source input: ", path);
			return kToolExitFailure;
		}
	driver::NativeOutputTransaction transaction(invocation.outfile);
	if (!transaction.open())
	{
		dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: cannot stage AST output: ", invocation.outfile);
		return kToolExitFailure;
	}
	auto& out = transaction.output();
	if(!dump_bytes::write_report(out,invocation.inputs.size()," translation units\n"))return kToolExitFailure;
	// Retain just one syntax owner at a time. The staged view cannot reach
	// the requested destination until every TU has succeeded.
	for (size_t i = 0; i < invocation.inputs.size(); ++i)
	{
		const auto& path = invocation.inputs[i];
		try
		{
			const auto start = phase_now();
			unique_ptr<syntax::SyntaxUnit> unit(new syntax::SyntaxUnit(preprocessors.for_input(path), path, true));
			syntax::ModuleIntentDocument document;
			bool module_view = false;
			if (!unit->parse())
			{
				if (unit->unsupported_module() == nullptr)
				{
					dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit->error());
					if (stats)
						report_ast_stats(path, *unit, milliseconds_since(start), 0);
					return kToolExitFailure;
				}
				unit.reset(new syntax::SyntaxUnit(preprocessors.for_input(path), path, true));
				if (!unit->inspect_module_source(document, false))
				{
					dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit->error());
					return kToolExitFailure;
				}
				module_view = true;
			}
			for (const auto& header : unit->dependency_headers(true))
				if (aliases_output(header))
				{
					dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: AST output aliases included header: ", header);
					return kToolExitFailure;
				}
			const auto parse_ms = milliseconds_since(start);
			const auto print_start = phase_now();
			if (!dump_bytes::write_report(out,"start translation unit ",i+1,'\n')||
			    !(module_view?syntax::PrintModuleIntentDocument(document,out):syntax::PrintTranslationUnit(unit->tree(),out))||
			    !dump_bytes::write_report(out,"end translation unit\n"))
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: cannot write staged AST output");
				return kToolExitFailure;
			}
			if (stats)
				report_ast_stats(path, *unit, parse_ms, milliseconds_since(print_start));
		}
		catch (const PreprocessError& e)
		{
			dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", path, ": ", e.what());
			return kToolExitFailure;
		}
	}
	if (!transaction.commit())
	{
		dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: cannot publish AST output: ", invocation.outfile);
		return kToolExitFailure;
	}
	return kToolExitSuccess;
}

bool consume_stats_flag(vector<string>& args)
{
	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == "--stats")
		{
			args.erase(args.begin() + i);
			return true;
		}
	}
	return false;
}

// `--stats` for --emit-types: the semantic graph's work counters, phase
// times and peak RSS per translation unit, on standard error.
void report_types_stats(const string& path, const syntax::SyntaxUnit& unit, const sema::SemanticGraph& graph,
	double parse_ms, double analyze_ms, double print_ms)
{
#if CPPGM_TELEMETRY_ENABLED
	const auto peak_rss=cxc::support::peak_rss_kib();
	dump_bytes::write_report_line(dump_bytes::stderr_sink(),
		"cppgm stats ", path, ": tokens=", unit.counters().tokens,
		" scopes=", graph.scopes, " bindings=", graph.bindings,
		" entities=", graph.entities, " types=", graph.types.size(),
		" names=", graph.names.names(), " lookups=", graph.names.lookups(),
		" type_intern_requests=", graph.types.intern_requests(), " type_intern_hits=", graph.types.intern_hits(),
		" type_intern_probes=", graph.types.intern_probes(), " name_find_calls=", graph.names.name_find_calls(),
		" name_find_fast_misses=", graph.names.name_find_fast_misses(), " name_find_probes=", graph.names.name_find_probes(),
		" namespace_visits=", graph.names.namespace_visits(), " member_cache=", graph.names.cached_member_lookups(),
		" parser_kept_searches=", unit.counters().kept_searches, " constant_evaluations=", graph.constant_evaluations,
		" constant_steps=", graph.constant_steps, " constant_call_builds=", graph.constant_call_builds,
		" constant_call_reuses=", graph.constant_call_reuses, " function_order_builds=", graph.function_order_builds,
		" function_order_reuses=", graph.function_order_reuses, " syntax_arena_bytes=", unit.counters().arena_bytes,
		" semantic_arena_bytes=", graph.arena.bytes_reserved(), " parse_ms=", dump_bytes::PhaseMilliseconds{parse_ms},
		" analyze_ms=", dump_bytes::PhaseMilliseconds{analyze_ms}, " print_ms=", dump_bytes::PhaseMilliseconds{print_ms},
		" peak_rss_kb=", peak_rss);
#endif
}

// --emit-types: each source file is a translation unit, parsed, analyzed
// into its semantic graph and dumped in command-line order. Any
// preprocessing, syntax or semantic error fails the whole run.
int run_emit_types_mode(vector<string> args)
{
	const bool stats = consume_stats_flag(args);
	const SourceOutputInvocation invocation = parse_source_output_invocation(args, false);
	SourcePreprocessors preprocessors(invocation);
    const auto aliases_output = [&](const string& path) {
        return cxc::gpu_compile::same_compile_facts_path(invocation.outfile,path);
    };
    for(const auto& path:invocation.inputs)
        if(aliases_output(path)) {
            dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: type output aliases source input: ", path);
            return kToolExitFailure;
        }
    driver::NativeOutputTransaction transaction(invocation.outfile);
    if(!transaction.open()) {
        dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: cannot stage type output: ", invocation.outfile);
        return kToolExitFailure;
    }
    auto& out=transaction.output();
    if(!dump_bytes::write_report(out,invocation.inputs.size()," translation units\n"))return kToolExitFailure;
	for (size_t i = 0; i < invocation.inputs.size(); ++i)
	{
		try
		{
			const PhaseMark parse_start = phase_now();
			const PreprocessorOptions& options = preprocessors.for_input(invocation.inputs[i]);
			syntax::SyntaxUnit unit(options, invocation.inputs[i]);
			if (!unit.parse())
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit.error());
				return kToolExitFailure;
			}
            for(const auto& header:unit.dependency_headers(true))
                if(aliases_output(header)) {
                    dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: type output aliases included header: ", header);
                    return kToolExitFailure;
                }
			const double parse_ms = milliseconds_since(parse_start);
			const PhaseMark analyze_start = phase_now();
			sema::SemanticGraph graph(options.plain_char_unsigned, options.target);
			// The parser's name bindings estimate the unit's (scope, name) pairs.
			graph.names.reserve(unit.counters().bindings);
			try
			{
				sema::Analyzer analyzer(graph, unit.identifiers());
				analyzer.set_source_language(options);
				analyzer.set_atomics_enabled(options.atomics_enabled);
				analyzer.set_hosted(options.driver_language());
				if (options.cxx_edition >= 23)
					analyzer.set_number_dialect(options.literals);
				analyzer.set_cxx_edition(options.cxx_edition, options.diagnose_cxx_extensions());
				analyzer.set_exceptions(options.modes.exceptions);
				analyzer.set_source_positions(&unit.positions());
				analyzer.analyze(unit.tree());
			}
			catch (const sema::SemanticError& e)
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit.describe(e.location(), e.what()));
				return kToolExitFailure;
			}
			catch (const InternalError& e)
			{
				throw unit.locate(e);
			}
			const double analyze_ms = milliseconds_since(analyze_start);
			const PhaseMark print_start = phase_now();
			if(!dump_bytes::write_report(out,"start translation unit ",i+1,'\n')||
			   !sema::PrintTypesDump(graph,out)||
			   !dump_bytes::write_report(out,"end translation unit\n"))return kToolExitFailure;
			if (stats)
				report_types_stats(
					invocation.inputs[i], unit, graph, parse_ms, analyze_ms, milliseconds_since(print_start));
		}
		catch (const PreprocessError& e)
		{
			dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", invocation.inputs[i], ": ", e.what());
			return kToolExitFailure;
		}
	}
    if(!transaction.commit()) {
        dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: cannot publish type output: ", invocation.outfile);
        return kToolExitFailure;
    }
    return kToolExitSuccess;
}

// `--stats` for --emit-semantics: the semantics mode's work counters.
void report_semantics_stats(const string& path, const sema::SemanticGraph& graph)
{
#if CPPGM_TELEMETRY_ENABLED
	dump_bytes::write_report_line(dump_bytes::stderr_sink(),
		"cppgm semantics ", path, ": expressions=", graph.expressions,
		" conversions=", graph.conversions, " constant_evaluations=", graph.constant_evaluations,
		" constant_steps=", graph.constant_steps, " constant_call_builds=", graph.constant_call_builds,
		" constant_call_reuses=", graph.constant_call_reuses, " constant_interpreter_runs=", graph.constant_interpreter_runs,
		" constant_steps_executed=", graph.constant_steps_executed, " constant_steps_reused=", graph.constant_steps_reused,
		" constant_steps_forced=", graph.constant_steps_forced, " constant_call_body_requests=", graph.constant_call_body_requests,
		" constant_call_body_executions=", graph.constant_call_body_executions, " constant_memo_requests=", graph.constant_memo_requests,
		" constant_memo_hits=", graph.constant_memo_hits, " constant_memo_misses=", graph.constant_memo_misses,
		" constant_memo_saturated=", graph.constant_memo_saturated, " constant_call_depth_peak=", graph.constant_call_depth_peak,
		" constant_step_rejections=", graph.constant_step_rejections, " constant_depth_rejections=", graph.constant_depth_rejections,
		" constant_call_proof_sites=", graph.constant_call_proof_sites, " constant_call_proof_observations=", graph.constant_call_proof_observations,
		" named_jump_requests=", graph.named_jump_requests, " named_jump_label_probes=", graph.named_jump_label_probes,
		" named_jump_matches=", graph.named_jump_matches, " named_jump_rejections=", graph.named_jump_rejections,
		" named_jump_depth_peak=", graph.named_jump_depth_peak, " named_jump_cache_hits=", graph.named_jump_cache_hits,
		" named_jump_cache_misses=", graph.named_jump_cache_misses, " deleted_reason_declarations=", graph.deleted_reason_declarations,
		" deleted_reason_uses=", graph.deleted_reason_uses, " resolutions=", graph.resolutions,
		" candidates=", graph.candidates, " overload_candidates=", graph.overload_candidates,
		" overload_viable=", graph.overload_viable, " conversion_sequences=", graph.conversion_sequences,
		" overload_comparisons=", graph.overload_comparisons, " conversion_rank_comparisons=", graph.conversion_rank_comparisons,
		" conversion_intern_requests=", graph.conversion_intern_requests, " conversion_intern_hits=", graph.conversion_intern_hits,
		" conversion_intern_probes=", graph.conversion_intern_probes, " conversion_intern_records=", graph.conversion_intern_records,
		" conversion_rehash_probes=", graph.conversion_rehash_probes, " specializations=", graph.specializations,
		" demands=", graph.demands, " override_steps=", graph.override_steps,
		" virtual_slots=", graph.virtual_slots, " class_layout_requests=", graph.class_layout_requests,
		" class_layout_hits=", graph.class_layout_hits, " class_layout_misses=", graph.class_layout_misses,
		" class_layout_builds=", graph.class_layout_builds, " class_layout_dependency_visits=", graph.class_layout_dependency_visits,
		" class_layout_fields=", graph.class_layout_fields, " class_layout_bases=", graph.class_layout_bases,
		" layout_work_steps=", graph.layout_work_steps, " empty_layout_conflict_checks=", graph.empty_layout_conflict_checks,
		" empty_layout_probes=", graph.empty_layout_probes, " virtual_slot_requests=", graph.virtual_slot_requests,
		" virtual_slot_hits=", graph.virtual_slot_hits, " virtual_slot_builds=", graph.virtual_slot_builds,
		" instantiated_classes=", graph.instantiated_classes, " instantiated_functions=", graph.instantiated_functions,
		" function_template_requests=", graph.function_template_requests, " function_template_hits=", graph.function_template_hits,
		" function_template_entities=", graph.function_template_entities, " class_template_requests=", graph.class_template_requests,
		" class_template_hits=", graph.class_template_hits, " class_template_entities=", graph.class_template_entities,
		" function_body_requests=", graph.function_body_requests, " function_body_reuses=", graph.function_body_reuses,
		" function_body_in_progress=", graph.function_body_in_progress, " class_body_requests=", graph.class_body_requests,
		" class_body_reuses=", graph.class_body_reuses, " class_body_in_progress=", graph.class_body_in_progress,
		" template_depth_peak=", graph.template_depth_peak, " constraint_predicate_requests=", graph.constraint_predicate_requests,
		" constraint_predicate_hits=", graph.constraint_predicate_hits, " constraint_predicate_evaluations=", graph.constraint_predicate_evaluations,
		" constraint_predicate_dependent=", graph.constraint_predicate_dependent, " constraint_atomic_checks=", graph.constraint_atomic_checks,
		" constraint_normalization_requests=", graph.constraint_normalization_requests, " constraint_normalization_hits=", graph.constraint_normalization_hits,
		" constraint_normalization_builds=", graph.constraint_normalization_builds, " constraint_atom_requests=", graph.constraint_atom_requests,
		" constraint_atom_hits=", graph.constraint_atom_hits, " constraint_subsumption_requests=", graph.constraint_subsumption_requests,
		" constraint_subsumption_hits=", graph.constraint_subsumption_hits, " constraint_subsumption_evaluations=", graph.constraint_subsumption_evaluations,
		" constraint_subsumption_steps=", graph.constraint_subsumption_steps, " partial_order_requests=", graph.partial_order_requests,
		" partial_order_hits=", graph.partial_order_hits, " partial_order_evaluations=", graph.partial_order_evaluations,
		" partial_matches=", graph.partial_matches, " partial_selections=", graph.partial_selections,
		" instantiated_arguments=", graph.instantiated_arguments, " instantiated_variables=", graph.instantiated_variables,
		" value_substitutions=", graph.value_substitutions, " partial_candidates=", graph.partial_candidates,
		" substitution_failures=", graph.substitution_failures, " limited_lookups=", graph.names.limited_lookups(),
		" base_steps=", graph.base_steps);
#endif
}

// --emit-semantics: each source file is a translation unit, parsed,
// analyzed in semantics mode (typed expressions, conversions, calls and
// statement rules on top of the PA6 graph) and dumped in command-line order
//. Any preprocessing, syntax or semantic error fails the whole run.
int run_emit_semantics_mode(vector<string> args, bool editor_facts = false)
{
    std::string editor_device = "cpu";
    for (const auto& argument : args)
        if (argument.compare(0,17,"--compile-device=") == 0) editor_device = argument.substr(17);
	const bool stats = consume_stats_flag(args);
	const SourceOutputInvocation invocation = parse_source_output_invocation(args, editor_facts, editor_facts, true);
	if (editor_facts && invocation.inputs.size() != 1) {
		dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: --emit-editor-facts requires exactly one translation unit");
		return kToolExitFailure;
	}
	SourcePreprocessors preprocessors(invocation);
	// Explicit file artifacts (including editor facts) stage once and publish
	// only complete output. Stdout editor facts borrow the live standard sink.
	const auto aliases_output = [&](const string& path) {
		return cxc::gpu_compile::same_compile_facts_path(invocation.outfile, path);
	};
	driver::SemanticArtifactOutput artifact(invocation.outfile,editor_facts);
	if(artifact.file_destination())
		for(const auto& path:invocation.inputs)
			if(aliases_output(path)) {
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: semantic output aliases source input: ", path);
				return kToolExitFailure;
			}
	if(!artifact.open()) {
		dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: cannot stage semantic output: ", invocation.outfile);
		return kToolExitFailure;
	}
	if(!editor_facts&&!dump_bytes::write_report(artifact.output(),invocation.inputs.size()," translation units\n"))return kToolExitFailure;
	for (size_t i = 0; i < invocation.inputs.size(); ++i)
	{
		try
		{
			const PhaseMark parse_start = phase_now();
			const PreprocessorOptions& options = preprocessors.for_input(invocation.inputs[i]);
			syntax::SyntaxUnit unit(options, invocation.inputs[i]);
			if (!unit.parse())
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit.error());
				return kToolExitFailure;
			}
			if (artifact.file_destination())
				for (const auto& header : unit.dependency_headers(true))
					if (aliases_output(header)) {
						dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: semantic output aliases included header: ", header);
						return kToolExitFailure;
					}
			const double parse_ms = milliseconds_since(parse_start);
			const PhaseMark analyze_start = phase_now();
			sema::SemanticGraph graph(options.plain_char_unsigned, options.target);
			graph.names.reserve(unit.counters().bindings);
			try
			{
				sema::Analyzer analyzer(graph, unit.identifiers(), sema::AnalysisMode::Semantics);
				analyzer.set_source_language(options);
				analyzer.set_atomics_enabled(options.atomics_enabled);
				analyzer.set_hosted(options.driver_language());
				if (options.cxx_edition >= 23)
					analyzer.set_number_dialect(options.literals);
				analyzer.set_cxx_edition(options.cxx_edition, options.diagnose_cxx_extensions());
				analyzer.set_exceptions(options.modes.exceptions);
				analyzer.set_constexpr_step_limit(invocation.constexpr_step_limit);
				analyzer.set_source_positions(&unit.positions());
				analyzer.analyze(unit.tree());
			}
			catch (const sema::SemanticError& e)
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit.describe(e.location(), e.what()));
				// The work was performed even when no semantic artifact
				// can be published. This is telemetry, never an acceptance.
				if (stats)
					report_semantics_stats(invocation.inputs[i], graph);
				return kToolExitFailure;
			}
			catch (const InternalError& e)
			{
				throw unit.locate(e);
			}
			const double analyze_ms = milliseconds_since(analyze_start);
			const PhaseMark print_start = phase_now();
			if (editor_facts)
			{
				const auto lexical_usage = unit.lexical_usage();
				if(!sema::PrintEditorFacts(unit.tree(),unit.positions(),invocation.inputs[i],artifact.output(),&graph,
					editor_device,&lexical_usage))return kToolExitFailure;
			}
			else {
				auto& out=artifact.output();
				if(!dump_bytes::write_report(out,"start translation unit ",i+1,'\n')||
				   !sema::PrintSemanticsDump(unit.tree(),graph,out)||
				   !dump_bytes::write_report(out,"end translation unit\n"))return kToolExitFailure;
			}
			if (stats)
			{
				report_types_stats(
					invocation.inputs[i], unit, graph, parse_ms, analyze_ms, milliseconds_since(print_start));
				report_semantics_stats(invocation.inputs[i], graph);
			}
		}
		catch (const PreprocessError& e)
		{
			dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", invocation.inputs[i], ": ", e.what());
			return kToolExitFailure;
		}
	}
	if(!artifact.finish()) {
		dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: cannot finish semantic output: ", invocation.outfile);
		return kToolExitFailure;
	}
	return kToolExitSuccess;
}

bool consume_flag(vector<string>& args, const char* flag)
{
	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == flag)
		{
			args.erase(args.begin() + i);
			return true;
		}
	}
	return false;
}

// `--stats` for --emit-lowir: the lowering's work counters and the
// program's size, phase times and peak RSS for the whole run.
void report_lowir_stats(const lower::LoweringCounters& counters, const lowir::Program& program, double front_ms,
	double lower_ms, double write_ms)
{
#if CPPGM_TELEMETRY_ENABLED
	const auto peak_rss=cxc::support::peak_rss_kib();
	dump_bytes::write_report_line(dump_bytes::stderr_sink(),
		"cppgm lowir stats: units=", counters.units, " functions=", counters.functions,
		" declarations=", counters.declarations, " globals=", counters.globals,
		" instructions=", counters.instructions, " blocks=", counters.blocks,
		" slots=", counters.slots, " mangled_names=", counters.mangled_names,
		" vtables=", counters.vtables, " virtual_slots=", counters.virtual_slots,
		" override_steps=", counters.override_steps, " class_layout_requests=", counters.class_layout_requests,
		" class_layout_hits=", counters.class_layout_hits, " class_layout_misses=", counters.class_layout_misses,
		" class_layout_builds=", counters.class_layout_builds, " class_layout_dependency_visits=", counters.class_layout_dependency_visits,
		" class_layout_fields=", counters.class_layout_fields, " class_layout_bases=", counters.class_layout_bases,
		" layout_work_steps=", counters.layout_work_steps, " empty_layout_conflict_checks=", counters.empty_layout_conflict_checks,
		" empty_layout_probes=", counters.empty_layout_probes, " virtual_slot_requests=", counters.virtual_slot_requests,
		" virtual_slot_hits=", counters.virtual_slot_hits, " virtual_slot_builds=", counters.virtual_slot_builds,
		" specializations=", counters.specializations, " instantiated_classes=", counters.instantiated_classes,
		" instantiated_functions=", counters.instantiated_functions, " instantiated_arguments=", counters.instantiated_arguments,
		" instantiated_variables=", counters.instantiated_variables, " value_substitutions=", counters.value_substitutions,
		" partial_candidates=", counters.partial_candidates, " substitution_failures=", counters.substitution_failures,
		" limited_lookups=", counters.limited_lookups, " constant_evaluations=", counters.constant_evaluations,
		" constant_steps=", counters.constant_steps, " base_steps=", counters.base_steps,
		" constant_call_builds=", counters.constant_call_builds, " constant_call_reuses=", counters.constant_call_reuses,
		" function_order_builds=", counters.function_order_builds, " function_order_reuses=", counters.function_order_reuses,
		" symbols=", program.symbols.size(), " names=", program.names.size(),
		" lowir_arena_bytes=", program.arena.bytes_reserved(), " front_ms=", dump_bytes::PhaseMilliseconds{front_ms},
		" lower_ms=", dump_bytes::PhaseMilliseconds{lower_ms}, " write_ms=", dump_bytes::PhaseMilliseconds{write_ms},
		" peak_rss_kb=", peak_rss);
#endif
}

// --emit-lowir: each source file is a translation unit, parsed, analyzed
// in semantics mode and lowered into one LowIR program built from
// the semantic facts; the unit's tree and graph are released before the
// next. The text writer is the output view. `--validate` checks the
// constructed program first (audit builds).
int run_emit_lowir_mode(vector<string> args)
{
	const bool native_view = consume_flag(args,"--cxc-native-lowir-view");
	const vector<string> given = args;
	const bool stats = consume_stats_flag(args);
	const bool requested_validation = consume_flag(args, "--validate");
	const bool validate = native_view || requested_validation;
	SourceOutputInvocation invocation = parse_source_output_invocation(args, true, false, true);
	invocation.optimizer.has_gnu_sincos = target_model::has_gnu_sincos(invocation.target);
	// The LowIR half of an object compile: a `.lowir` output (the
	// toolchain's LowIR object input, `-c x.lowir`) with the object
	// compile's debug-information level stated (-g0, -gline-tables-only)
	// is the program `-c -o x.o` compiles: the driver's -S -emit-lowir
	// writes it, so the object it gives is the direct compile's (PA33
	// object roundtrip).
	if (!native_view && invocation.debug_level && ends_with(invocation.outfile, ".lowir"))
	{
		if (validate)
			throw InvocationError("--validate checks the LowIR view, not an object compile's LowIR");
		vector<string> compile = { "-S", "-emit-lowir" };
		for (const string& arg : given)
			if (arg != "--hosted")
				compile.push_back(arg);
		return driver::run_toolchain(compile, source_preprocessor_options());
	}
	// Otherwise the output is the course's LowIR view, --hosted or not
	// (the help text: --hosted
	// selects the host environment, which this view preprocesses in
	// anyway), which the LowIR lanes compare, the course's lowir and
	// lowiropt read and the supplied course back end runs (PA12 controls:
	// `--emit-lowir -O0 -o x.lowir`), as `.obj` names the course's object.
	// Both are LowIR that lowir and lowiropt read, and state the
	// instruction facts the lowering proved (lowir.md "Instruction Facts"),
	// which the object compile reads.
	// Select host headers before applying target-specific predefines, as -c
	// does. The target can mark the resulting environment hosted on its own.
	if (!native_view)
		invocation.hosted = true; // private course reference view
	SourcePreprocessors preprocessors(invocation);
	const auto aliases_output = [&](const string& path) {
		return cxc::gpu_compile::same_compile_facts_path(invocation.outfile,path);
	};
	for (const auto& path : invocation.inputs)
		if (aliases_output(path)) {
			dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: LowIR output aliases source input: ", path);
			return kToolExitFailure;
		}
	lowir::Program program;
	lower::ProgramLowering lowering(program);
	lowering.set_zero_automatic_variables(invocation.zero_automatic_variables);
	// Definitions are written as they complete and their bodies released,
	// except when the whole program is validated first.
	lowir::DefinitionStream definitions;
	const bool optimizing = invocation.optimizer.level > 0;
	if (!validate && !optimizing)
		lowering.set_definition_stream(&definitions);
	lowering.set_macho_objects(target_model::is_darwin(invocation.target));
	lowering.set_optimizing(invocation.optimizer.level >= 2);
	lowering.set_strict_aliasing(invocation.strict_aliasing);
	lowering.set_popcnt(invocation.popcnt);
	// The LowIR view carries the source's debug locations when debug
	// information is asked for.
	lowering.set_debug_locations(invocation.debug_info);
	lowering.set_debug_types(invocation.debug_types);
	double front_ms = 0, lower_ms = 0;
	for (size_t i = 0; i < invocation.inputs.size(); ++i)
	{
		try
		{
			const PhaseMark front_start = phase_now();
			const PreprocessorOptions& options = preprocessors.for_input(invocation.inputs[i]);
			lowering.set_exceptions(options.modes.exceptions);
			syntax::SyntaxUnit unit(options, invocation.inputs[i]);
			if (!unit.parse())
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit.error());
				return kToolExitFailure;
			}
			for (const auto& header : unit.dependency_headers(true))
				if (aliases_output(header)) {
					dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: LowIR output aliases included header: ", header);
					return kToolExitFailure;
				}
			sema::SemanticGraph graph(options.plain_char_unsigned, options.target);
			graph.names.reserve(unit.counters().bindings);
			sema::Analyzer analyzer(graph, unit.identifiers(), sema::AnalysisMode::Semantics);
			analyzer.set_source_language(options);
			analyzer.set_atomics_enabled(options.atomics_enabled);
			analyzer.set_hosted(options.driver_language());
			if (options.cxx_edition >= 23)
				analyzer.set_number_dialect(options.literals);
			analyzer.set_cxx_edition(options.cxx_edition, options.diagnose_cxx_extensions());
			analyzer.set_exceptions(options.modes.exceptions);
			analyzer.set_constexpr_step_limit(invocation.constexpr_step_limit);
			analyzer.set_source_positions(&unit.positions());
			try
			{
				analyzer.analyze(unit.tree());
			}
			catch (const sema::SemanticError& e)
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit.describe(e.location(), e.what()));
				return kToolExitFailure;
			}
			catch (const InternalError& e)
			{
				throw unit.locate(e);
			}
			front_ms += milliseconds_since(front_start);
			const PhaseMark lower_start = phase_now();
			try
			{
				lowering.lower_unit(unit.tree(), graph, analyzer);
			}
			catch (const lower::LoweringError& e)
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit.describe(e.location(), e.what()));
				return kToolExitFailure;
			}
			catch (const sema::SemanticError& e)
			{
				dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", unit.describe(e.location(), e.what()));
				return kToolExitFailure;
			}
			catch (const InternalError& e)
			{
				throw unit.locate(e);
			}
			lowering.counters().override_steps += graph.override_steps;
			lowering.counters().class_layout_requests += graph.class_layout_requests;
			lowering.counters().class_layout_hits += graph.class_layout_hits;
			lowering.counters().class_layout_misses += graph.class_layout_misses;
			lowering.counters().class_layout_builds += graph.class_layout_builds;
			lowering.counters().class_layout_dependency_visits += graph.class_layout_dependency_visits;
			lowering.counters().class_layout_fields += graph.class_layout_fields;
			lowering.counters().class_layout_bases += graph.class_layout_bases;
			lowering.counters().layout_work_steps += graph.layout_work_steps;
			lowering.counters().empty_layout_conflict_checks += graph.empty_layout_conflict_checks;
			lowering.counters().empty_layout_probes += graph.empty_layout_probes;
			lowering.counters().virtual_slot_requests += graph.virtual_slot_requests;
			lowering.counters().virtual_slot_hits += graph.virtual_slot_hits;
			lowering.counters().virtual_slot_builds += graph.virtual_slot_builds;
			lowering.counters().virtual_slots += graph.virtual_slots;
			lowering.counters().specializations += graph.specializations;
			lowering.counters().instantiated_classes += graph.instantiated_classes;
			lowering.counters().instantiated_functions += graph.instantiated_functions;
			lowering.counters().instantiated_arguments += graph.instantiated_arguments;
			lowering.counters().instantiated_variables += graph.instantiated_variables;
			lowering.counters().value_substitutions += graph.value_substitutions;
			lowering.counters().partial_candidates += graph.partial_candidates;
			lowering.counters().substitution_failures += graph.substitution_failures;
			lowering.counters().limited_lookups += graph.names.limited_lookups();
			lowering.counters().constant_evaluations += graph.constant_evaluations;
			lowering.counters().constant_steps += graph.constant_steps;
			lowering.counters().constant_call_builds += graph.constant_call_builds;
			lowering.counters().constant_call_reuses += graph.constant_call_reuses;
			lowering.counters().function_order_builds += graph.function_order_builds;
			lowering.counters().function_order_reuses += graph.function_order_reuses;
			lowering.counters().base_steps += graph.base_steps;
			lower_ms += milliseconds_since(lower_start);
		}
		catch (const PreprocessError& e)
		{
			dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", invocation.inputs[i], ": ", e.what());
			return kToolExitFailure;
		}
	}
	lowering.finish();
	if (validate)
	{
		lowir::Diagnostic diagnostic;
		if (!lowir::validate_constructed_program(program, diagnostic))
			throw InternalError("invalid LowIR: " + lowir::describe(program, diagnostic));
	}
	opt::OptimizerStats optimizer_stats;
	if (optimizing)
	{
		opt::optimize_program(program, invocation.optimizer, &optimizer_stats);
		lowir::Diagnostic diagnostic;
		if (validate && !lowir::validate_constructed_program(program, diagnostic))
			throw InternalError("optimized LowIR is invalid: " + lowir::describe(program, diagnostic));
	}
	const PhaseMark write_start = phase_now();
	driver::NativeOutputTransaction transaction(invocation.outfile);
	string staged;
	const bool written = transaction.stage_external(staged) &&
		(validate || optimizing ? lowir::write_program_file(program, staged)
							 : lowir::write_program_file(program, definitions, staged)) &&
		transaction.commit_external();
	if (!written)
	{
		dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: cannot write ", invocation.outfile);
		return kToolExitFailure;
	}
	if (stats)
	{
		report_lowir_stats(lowering.counters(), program, front_ms, lower_ms, milliseconds_since(write_start));
		if (optimizing)
			dump_bytes::write_report_line(dump_bytes::stderr_sink(), opt::describe_stats(optimizer_stats));
	}
	return kToolExitSuccess;
}

int run_driver_mode(const vector<string>& args)
{
	const DriverInvocation invocation = parse_driver_invocation(args);
	switch (invocation.mode)
	{
	case DriverMode::Query:
		return driver::run_query(args[invocation.query_index]);
	case DriverMode::Preprocess:
	case DriverMode::Compile:
	case DriverMode::Link:
		return driver::run_toolchain(args, source_preprocessor_options());
	}
	throw InternalError("unreachable driver mode");
}

int run_cppgm(const vector<string>& raw_args)
{
	if (!telemetry::kEnabled && (has_arg(raw_args, "--stats") || has_arg(raw_args, "--stats-functions")))
		throw InvocationError(telemetry::kUnavailable);

	if (has_arg(raw_args, "--batch-stdin"))
	{
		return run_not_implemented_batch_mode();
	}

	if (has_help_arg(raw_args))
	{
		// The course's flags, then this compiler's (the header: a tool may
		// list more).
		dump_bytes::write_report(dump_bytes::stdout_sink(), cppgm_help_text(), "\n", "this compiler's flags:\n"
				"  -E -P              write preprocessed source without line markers\n"
				"  -S -emit-lowir      write the LowIR that -c compiles, after the LowIR optimizer\n"
				"                      (default output: <input>.lowir)\n"
				"  -fno-lowir-passes   compile without the LowIR optimizer; the back end runs at the -O level\n"
				"  -fconstexpr-ops-limit=<n>  set the work limit for one constant evaluation\n"
				"  -Oz                optimize for smaller code\n"
				"  -flto              fold identical Wasm functions; on AArch64, use full source LTO\n"
				"  -flto=full         optimize consecutive sources together on Wasm, Linux x86-64 and AArch64\n"
				"                      on supported native targets, -c with -o writes one combined object\n");
		return kToolExitSuccess;
	}

	vector<string> args = raw_args;
	const EmitMode mode = parse_emit_mode(args);

	switch (mode)
	{
	case EmitMode::Ast:
		return run_emit_ast_mode(args);
	case EmitMode::Types:
		return run_emit_types_mode(args);
	case EmitMode::Semantics:
		return run_emit_semantics_mode(args);
	case EmitMode::EditorFacts:
		return run_emit_semantics_mode(args, true);
	case EmitMode::LowIR:
		return run_emit_lowir_mode(args);
	case EmitMode::None:
		return run_driver_mode(args);
	}

	throw InternalError("unreachable emit mode");
}

} // namespace

int main(int argc, char** argv)
{
	try
	{
		return run_cppgm(collect_args(argc, argv));
	}
	catch (const InternalError& e)
	{
		dump_bytes::write_report_line(dump_bytes::stderr_sink(), "internal compiler error: ", e.what());
		return CPPGM_EXIT_INTERNAL_ERROR;
	}
	catch (const exception& e)
	{
		dump_bytes::write_report_line(dump_bytes::stderr_sink(), "ERROR: ", e.what());
		return kToolExitFailure;
	}
}
