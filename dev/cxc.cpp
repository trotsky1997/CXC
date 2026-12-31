// CXC's two compilation paths share one option planner. The native path
// enters the cppgm compiler in-process, including all --emit-* requests.
#include "cxc_platform.h"
#include "cxc_interpret.h"
#include "src/driver/cli_value_options.h"
#include "src/driver/driver_sysroot_arguments.h"
#include "src/driver/driver_linked_gnu_policy.h"
#include "src/support/driver_base64_string.h"
#include "src/support/driver_quoted_string.h"
#include "src/support/driver_fact_records.h"
#include "src/support/driver_compile_stream.h"
#ifndef CXC_CROSS_MINGW
#include "src/driver/native_sdk_discovery.h"
#include "src/driver/native_module_bmi.h"
#include "src/driver/native_module_bmi_json.h"
#endif
#include <algorithm>
#include <memory>
#include "src/support/device_counter.h"
#ifndef CXC_CROSS_MINGW
#include "src/gpu_compile/stages.hpp"
#include "src/native/target.h"
#endif
#ifdef CXC_LINK_GNU
extern "C" int cxc_gnu_main(int argc, char** argv);
#endif

#ifndef CXC_CROSS_MINGW
int cxc_native_main(int argc, char** argv);
#endif

namespace cxc {
namespace {
namespace byte_output = ::cxc::support::byte_output;
const char* const kStandalone[] = { "cxlibc", "cxlibcpp", "cxcabi", "cxcrt", "cxcunwind" };
const char kVersion[] = "0.1.0";
const char kUpstream[] = "4ce048f93c9e00461b22ef3942136948da35275e";

struct Request
{
	std::string engine = "auto";
	// Preserve the pre-normalized request for query metadata. The selected
	// engine remains the existing dispatch value and legacy JSON field.
	std::string engine_requested = "auto";
	const char* engine_origin = "sdk-default";
	const char* engine_reason = "hosted-sdk-default";
	std::string compile_device = "cpu";
	bool compile_device_explicit = false;
	// Native target query facts use the same parser as native toolchain.cpp.
	Strings requested_targets;
	bool target_modifier_opaque = false;
	std::string standard;
	std::string runtime = "auto";
	std::string safety;
	bool portable = false;
	bool safety_report = false;
	std::string error;
	Strings features;
	Strings proposal_options;
	Strings rest;
	std::size_t frontend_rest_offset = 0;
	bool native = false;
    bool cpp2 = false;
	bool internal_link = false;
	bool version = false;
	bool help = false;
	bool plan = false;
	bool json = false;
	std::vector<size_t> json_positions;
	size_t inputs = 0;
	bool external_facts = false;
	bool end_options = false;
	bool c_input = false;
	bool no_defaults = false;
	bool no_cxx_headers = false;
	bool skip_runtime = false;
	bool compile_only = false;
	bool static_runtime = false;
	bool custom_entry = false;
	bool interpret = false, execution_mode_explicit = false;
	size_t primary_emits = 0;
	bool compile_facts = false, link_facts = false, program_facts = false;
	bool primary_stage_flag = false;
	Strings interpreter_arguments;
};

using ::driver::begins;

bool hosted()
{
    return driver::linked_gnu_available();
}

bool gpu_stage_built()
{
#ifndef CXC_CROSS_MINGW
	return gpu_compile::gpu_backend_built();
#else
	return false;
#endif
}


void experiments(Request& request, const std::string& list)
{
	size_t begin = 0;
	for (;;)
	{
		const size_t end = list.find(',', begin);
		const std::string name = list.substr(begin, end - begin);
		if (name == "reflection" || name == "contracts" || name == "modules" || name == "pattern-matching")
			request.features.push_back("-f" + name);
		else
			request.error = "unknown experimental feature '" + name + "'";
		if (end == std::string::npos)
			break;
		begin = end + 1;
	}
}

bool header_language(const std::string& value)
{
	return value == "c++-header" || value == "c-header" || value == "objective-c-header" ||
		value == "objective-c++-header";
}

bool header_name(const std::string& value)
{
	const size_t pos = value.rfind('.');
	if (pos == std::string::npos)
		return false;
	const std::string extension = value.substr(pos);
	return extension == ".h" || extension == ".hh" || extension == ".hpp" || extension == ".hxx" || extension == ".H" ||
		extension == ".h++" || extension == ".tcc";
}

std::string interpreter_option(const std::string& arg)
{
	// Only the explicit interpret subcommand owns these spellings.
	const std::string name = arg.substr(0, arg.find('='));
	const char* const options[] = {"--argv", "--entry", "--arg", "--program-name", "--program-arg",
		"--max-steps", "--max-depth", "--max-memory", "--max-objects", "--max-output", "--max-input"};
	for (const char* option : options)
		if (name == option) return "--interpret-" + arg.substr(2);
	return arg;
}

void parse(Request& request, const Strings& args, bool canonical_interpret)
{
	std::string language, interpreted_source;
	bool header = false, other = false, inferred_c = false;
	bool argv_mode = false, program_named = false;
	size_t program_argument_count = 0, scalar_argument_count = 0;
	for (size_t i = 1; i < args.size(); ++i)
	{
		const std::string arg = canonical_interpret ? interpreter_option(args[i]) : args[i];
		if (arg == "--interpret" || begins(arg, "--mode=") || begins(arg, "--execution-mode=") || arg == "--mode" || arg == "--execution-mode")
		{
			std::string mode = arg == "--interpret" ? "interpret" : arg.find('=') != std::string::npos ? arg.substr(arg.find('=') + 1) : i + 1 < args.size() ? args[++i] : "";
			if (mode != "compile" && mode != "interpret") request.error = "execution mode requires compile or interpret";
			else if (request.execution_mode_explicit && request.interpret != (mode == "interpret")) request.error = "conflicting execution modes";
			else { request.interpret = mode == "interpret"; request.execution_mode_explicit = true; }
			continue;
		}
		if (arg == "--interpret-argv")
		{
			if (!argv_mode) request.interpreter_arguments.push_back("--argv");
			argv_mode = true; continue;
		}
		if (begins(arg, "--interpret-entry") || begins(arg, "--interpret-max-") || begins(arg,"--interpret-arg") || begins(arg,"--interpret-program-"))
		{
			const size_t equal = arg.find('=');
			const std::string flag = arg.substr(0, equal);
			std::string translated = flag == "--interpret-program-name" ? "--program-name" : flag == "--interpret-program-arg" ? "--program-arg" :
				flag == "--interpret-arg" ? "--arg" : flag == "--interpret-entry" ? "--entry" : flag == "--interpret-max-steps" ? "--max-steps" :
				flag == "--interpret-max-depth" ? "--max-depth" : flag == "--interpret-max-memory" ? "--max-memory" : flag == "--interpret-max-objects" ? "--max-objects" : flag == "--interpret-max-output" ? "--max-output" : flag == "--interpret-max-input" ? "--max-input" : "";
			const bool supplied = equal != std::string::npos || i + 1 < args.size();
			std::string value = equal != std::string::npos ? arg.substr(equal + 1) : i + 1 < args.size() ? args[++i] : "";
			const bool program_value = translated == "--program-name" || translated == "--program-arg";
			if (translated.empty() || !supplied || (!program_value && value.empty()) ||
				(!program_value && translated != "--entry" && translated != "--arg" && value.find_first_not_of("0123456789") != std::string::npos))
				request.error = "invalid interpreter option or budget";
			else {
				if (translated == "--arg") ++scalar_argument_count;
				if (translated == "--program-name") {
					if (program_named) request.error = "specify interpreted program name only once";
					program_named = true;
				}
				if (translated == "--program-arg" && ++program_argument_count > 256) request.error = "program argument count exceeds 256";
				request.interpreter_arguments.push_back(translated); request.interpreter_arguments.push_back(value);
			}
			continue;
		}
		if (arg == "--")
		{
			if (canonical_interpret)
			{
				if (!argv_mode) request.interpreter_arguments.push_back("--argv");
				argv_mode = true;
				for (++i; i < args.size(); ++i)
				{
					if (++program_argument_count > 256)
					{
						request.error = "program argument count exceeds 256";
						break;
					}
					request.interpreter_arguments.push_back("--program-arg");
					request.interpreter_arguments.push_back(args[i]);
				}
				break;
			}
			request.end_options = true;
            for(size_t j=i+1;j<args.size();++j)
                if(args[j].size()>5&&args[j].compare(args[j].size()-5,5,".cpp2")==0)request.cpp2=request.native=true;
			request.rest.insert(request.rest.end(), args.begin() + i, args.end());
			break;
		}
		if (arg == "--compile-facts" || begins(arg, "--compile-facts=") ||
			arg == "--link-facts" || begins(arg, "--link-facts=") ||
			begins(arg, "--emit-compile-facts=") || begins(arg, "--emit-link-facts="))
		{
			const bool compile = arg == "--compile-facts" || begins(arg, "--compile-facts=") ||
				begins(arg, "--emit-compile-facts=");
			if (compile) request.compile_facts = true;
			else request.link_facts = true;
			request.native = true;
			const auto equal = arg.find('=');
			if (equal == std::string::npos && i + 1 == args.size())
				request.error = "missing value for " + arg;
			else
			{
				const std::string value = equal == std::string::npos ? args[++i] : arg.substr(equal + 1);
				request.rest.push_back(std::string(compile ? "--emit-compile-facts=" : "--emit-link-facts=") + value);
			}
		}
        else if (begins(arg,"--native-shared-library=") || begins(arg,"--native-library-path="))
        {
            request.native = true;
            request.rest.push_back(arg);
        }
        else if (begins(arg, "--emit-program-facts="))
        {
            request.program_facts = request.native = true;
            request.rest.push_back(arg);
        }
		else if (begins(arg, "--backend="))
			request.engine = arg.substr(10);
		else if (arg == "--backend" && i + 1 < args.size())
			request.engine = args[++i];
		else if (arg == "--backend")
			request.error = "missing --backend value";
		else if (begins(arg, "--compile-device="))
		{
			request.compile_device = arg.substr(17);
			request.compile_device_explicit = true;
		}
		else if (arg == "--compile-device" && i + 1 < args.size())
		{
			request.compile_device = args[++i];
			request.compile_device_explicit = true;
		}
		else if (arg == "--compile-device")
			request.error = "missing --compile-device value";
		else if (arg == "--version")
			request.version = true;
		else if (arg == "--help" || arg == "-h")
			request.help = true;
		else if (arg == "--print-plan" || arg == "--print-config" || arg == "--plan")
			request.plan = true;
		else if (arg == "--json")
		{
			request.json = true;
			request.json_positions.push_back(i);
		}
		else if (arg == "--linker=cxclinker" || arg == "--internal-link")
		{
			if (!request.internal_link)
				request.rest.push_back("--internal-link");
			request.internal_link = request.native = true;
		}
		else if (begins(arg, "--linker="))
			request.error = "unsupported linker '" + arg.substr(9) + "'";
		else if (begins(arg, "--runtime="))
		{
			request.runtime = arg.substr(10);
			if (request.runtime != "auto" && request.runtime != "shared" && request.runtime != "static" &&
				request.runtime != "freestanding")
				request.error = "unsupported runtime selection '" + request.runtime + "'";
		}
		else if (arg == "--strict" || arg == "--verified" || begins(arg, "--safety=") || begins(arg, "-fcx-safety="))
		{
			std::string mode = arg == "--strict" ? "strict" : arg == "--verified" ? "verified" : arg.substr(arg.find('=') + 1);
			if (mode != "strict" && mode != "verified" && mode != "legacy")
				request.error = "unknown CXC safety mode";
			if (!request.safety.empty() && mode != request.safety)
				request.error = "conflicting CXC safety modes";
			request.safety = mode;
		}
		else if (arg == "--portable" || arg == "-fcx-portable")
			request.portable = true;
		else if (begins(arg, "--safety-report=") || begins(arg, "-fcx-safety-report="))
		{
			std::string file = arg.substr(arg.find('=') + 1);
			if (file.empty() || request.safety_report)
				request.error = "specify one safety report path";
			request.rest.push_back("-fcx-safety-report=" + file);
			request.safety_report = true;
		}
		else if (arg == "--experimental")
			experiments(request, "reflection,contracts,pattern-matching");
		else if (begins(arg, "--experimental="))
			experiments(request, arg.substr(15));
		else if (begins(arg, "-std=") || begins(arg, "--std="))
		{
			request.standard = arg.substr(arg.find('=') + 1);
			if (request.standard.empty())
				request.error = "missing -std value";
		}
		else if ((arg == "-std" || arg == "--std") && i + 1 < args.size())
			request.standard = args[++i];
		else if (arg == "-std" || arg == "--std")
			request.error = "missing -std value";
		else
		{
			if (arg == "--emit-ast" || arg == "--emit-types" || arg == "--emit-semantics" ||
				arg == "--emit-editor-facts" || arg == "--emit-lowir")
				++request.primary_emits;
			request.primary_stage_flag |= arg == "-c" || arg == "-S" || arg == "-E" || arg == "-fsyntax-only" ||
				arg == "-M" || arg == "-MM" || arg == "-fmodule-only" || arg == "-r" || arg == "-emit-lowir";
			request.native |= begins(arg,"--strict-provider=") || begins(arg,"--strict-provider-dir=");
			request.native |= arg=="--module-ordinary" || begins(arg,"--module-recheck-private=") || begins(arg,"--module-recheck-facts=") || begins(arg,"--module-query-facts=") || begins(arg,"--cpp2-facts=") || arg=="--strict-program" || begins(arg,"--strict-module-program=") || begins(arg,"--ownership-facts=") || begins(arg, "--impact-facts=") || begins(arg, "--typed-facts=") || begins(arg,"--native-include-trace=") || begins(arg,"--native-header-batch=") || arg=="--native-analysis-completion" || begins(arg,"--native-analysis-facts=") || begins(arg,"--dependency-facts=") || begins(arg,"--sdk-component=") || begins(arg, "--diagnostic-facts=") || begins(arg, "--module-import=") || begins(arg, "--module-import-facts=") || begins(arg, "--module-provider=") || begins(arg,"--module-batch=") || begins(arg,"--module-batch-facts=") || begins(arg, "--module-bmi=") || begins(arg, "--module-facts=") || begins(arg, "--emit-") || arg == "-emit-lowir" || arg == "-fno-lowir-passes" ||
				arg == "--stats-header" || arg == "--stats-functions" || begins(arg, "--target=wasm");
			if (begins(arg, "-fcontract") || begins(arg, "-fno-contract") ||
				begins(arg, "-fpattern-matching") || begins(arg, "-fno-pattern-matching") ||
				begins(arg, "-freflection") || begins(arg, "-fno-reflection"))
				request.proposal_options.push_back(arg);
			request.external_facts |= begins(arg, "-fcx-diagnostic-facts=");
			request.no_defaults |= !arg.empty() && arg[0] == '@';
			if (begins(arg, "--target="))
				request.requested_targets.push_back(arg.substr(9));
			// Do not predict the final target when additional target-changing
			// options need the full toolchain invocation parser.
			request.target_modifier_opaque |= arg == "-m16" || arg == "-m32" ||
				arg == "-m64" || arg == "-target" || begins(arg, "-target=");
			request.no_cxx_headers |= arg == "-nostdinc" || arg == "-nostdinc++";
			request.compile_only |= arg == "-c" || arg == "-S" || arg == "-E" || arg == "-M" || arg == "-MM" ||
				arg == "-fsyntax-only" || arg == "-fmodule-only" || arg == "-r" || begins(arg, "-print-") ||
				begins(arg, "-dump");
			request.skip_runtime |= arg == "-shared" || arg == "-r" || arg == "-c" || arg == "-S" || arg == "-E" ||
				arg == "-M" || arg == "-MM" || arg == "-nostdlib" || arg == "-nodefaultlibs" || arg == "-nostdlib++" ||
				arg == "-fsyntax-only" || arg == "-fpreprocessed" || arg == "-fmodule-only" || arg == "--sysroot" ||
				begins(arg, "--sysroot=") || arg == "-isysroot" || begins(arg, "-print-") || begins(arg, "-dump") ||
				begins(arg, "-fsanitize=") || arg == "-nostartfiles";
			request.custom_entry |= arg == "-nostartfiles" || arg == "-e" || arg == "--entry" ||
				begins(arg, "--entry=") || begins(arg, "-Wl,-e,") || begins(arg, "-Wl,--entry=") ||
				begins(arg, "-Wl,--entry,") || begins(arg, "-Wl,-e=");
			request.static_runtime |= arg == "-static" || arg == "-static-libstdc++" || arg == "-static-pie";
			if ((begins(arg, "-x") && arg.size() > 2) || begins(arg, "--language="))
			{
				language = begins(arg, "--language=") ? arg.substr(11) : arg.substr(2);
				request.c_input = language == "c" || language == "c-header" || language == "assembler" ||
					language == "assembler-with-cpp";
			}
			else if (arg == "-" || (!arg.empty() && arg[0] != '-'))
			{
				++request.inputs;
				if (request.inputs == 1) interpreted_source = arg;
				const bool automatic = language.empty() || language == "none";
				if(automatic && arg.size()>2 && arg.compare(arg.size()-2,2,".c")==0) inferred_c=true;
                if(arg.size()>5 && arg.compare(arg.size()-5,5,".cpp2")==0)request.cpp2=request.native=true;
				if (header_language(language) || (automatic && header_name(arg)))
					header = true;
				else
					other = true;
			}
			request.rest.push_back(arg);
			if (driver::takes_value(arg) && i + 1 == args.size())
				request.error = "missing value for " + arg;
			if (driver::takes_value(arg) && i + 1 < args.size())
			{
				const std::string& value = args[++i];
				request.rest.push_back(value);
				if (arg == "-x" || arg == "--language")
				{
					language = value;
					request.c_input = value == "c" || value == "c-header" || value == "assembler" ||
						value == "assembler-with-cpp";
				}
				if (arg == "--target")
				{
					request.requested_targets.push_back(value);
					if (begins(value, "wasm"))
						request.native = true;
				}
			}
		}
	}
	if(request.cpp2&&(request.interpret||request.primary_emits))request.error="Native Cpp2 requires the explicit -c object route";
	if (argv_mode && scalar_argument_count) request.error = "--interpret-argv and typed --interpret-arg values are mutually exclusive";
	if (!argv_mode && (program_named || program_argument_count)) request.error = "interpreted program name and arguments require --interpret-argv";
	if (argv_mode && !program_named && request.inputs >= 1) {
		const auto slash = interpreted_source.find_last_of("/\\");
		request.interpreter_arguments.push_back("--program-name");
		request.interpreter_arguments.push_back(interpreted_source == "-" ? "<stdin>" : interpreted_source.substr(slash == std::string::npos ? 0 : slash + 1));
	}
	if (request.interpret)
	{
		request.native = request.compile_only = true;
		// Interpretation enters the actual C frontend for C dialects. Infer .c
		// only when neither -x nor -std explicitly chooses another language.
		const bool automatic=language.empty() || language=="none";
		if(request.standard.empty() && ((automatic && inferred_c && request.inputs>=1) || language=="c"))
		{
			request.c_input=true; request.standard="c23";
		}
		else if(!request.standard.empty() &&
			((begins(request.standard,"c") && !begins(request.standard,"c++")) ||
			 (begins(request.standard,"gnu") && !begins(request.standard,"gnu++")) || begins(request.standard,"iso9899:")))
			request.c_input=true;
	}
	if (!request.interpreter_arguments.empty() && !request.interpret) request.error = "interpreter options require --interpret";
	if (request.interpret && request.compile_facts)
		request.error = "compile facts require native compilation mode";
	if (request.interpret && request.link_facts)
		request.error = "link facts require a native ELF executable link";
	if (request.primary_emits && (request.compile_facts || request.link_facts))
		request.error = "compile/link facts are sidecars of compilation/linking, not a primary emit view";
    if (request.program_facts && (request.interpret || request.primary_emits))
        request.error = "program facts require native compilation mode, not interpretation or a primary emit view";
    // A PCH is a compiler output. Link flags such as -static-libstdc++
	// can otherwise give the GNU driver a spurious linker input.
	if (header && !other)
		request.compile_only = request.skip_runtime = true;
	request.engine_requested = request.engine;
	if (request.engine == "auto")
	{
		if (request.native)
		{
			request.engine = "native";
			request.engine_origin = "action-requirement";
			request.engine_reason = "native-action-required";
		}
		else if (!hosted())
		{
			request.engine = "native";
			request.engine_origin = "sdk-default";
			request.engine_reason = "hosted-backend-unavailable";
		}
		else
			request.engine = "gcc";
	}
	else
	{
		request.engine_origin = "explicit";
		request.engine_reason = request.engine == "gnu" ? "legacy-gnu-alias" : "explicit-backend";
	}
	if (request.engine == "gnu")
		request.engine = "gcc";
	if (request.engine != "native" && request.engine != "gcc")
		request.error = "unsupported backend '" + request.engine + "'";
	if (request.compile_device != "cpu" && request.compile_device != "gpu" && request.compile_device != "auto")
		request.error = "--compile-device requires cpu, gpu or auto";
	if (request.engine == "gcc" && request.compile_device == "gpu")
		request.error = "--compile-device=gpu requires --backend=native; the hosted GNU frontend has no device-stage hook";
#ifdef CXC_CROSS_MINGW
	if (request.engine == "native")
		request.error = "this Windows cross driver only emits code through the hosted backend";
#endif
	driver::require_linked_gnu(request.engine,request.error);
	if (request.native && request.engine != "native")
		request.error = "this compilation requires --backend=native";
#ifndef CXC_CROSS_MINGW
	if (request.engine == "native" && (request.plan || request.version) && request.error.empty())
		for (const auto& value : request.requested_targets)
		{
			native::Target target;
			if (!native::parse_target(value, target))
			{
				request.error = "unsupported target: " + value;
				break;
			}
		}
#endif
	if (request.engine == "native" && (!request.features.empty() || !request.proposal_options.empty()))
	{
		// These are dialect features in the Native parser. Reject requests
		// for unimplemented variants, particularly silent contract modes.
		const auto& mode = request.standard;
		const bool next = (mode.empty() && !request.features.empty()) || mode == "c++29" ||
			mode == "gnu++29" || mode == "c++2d" || mode == "gnu++2d";
		const bool modern = next || mode == "c++26" || mode == "gnu++26" || mode == "c++2c" || mode == "gnu++2c";
		auto validate = [&](const std::string& option) {
			if (option == "-fpattern-matching")
			{
				if (!next || request.c_input)
					request.error = "native value-pattern matching requires C++29";
			}
			else if (option == "-fcontracts" || option == "-fcontract-evaluation-semantic=enforce" ||
				option == "-freflection")
			{
				if (!modern || request.c_input)
					request.error = "native contracts and type reflection require C++26 or later";
			}
			else
				request.error = "unsupported Native experimental option: " + option;
		};
		for (const auto& option : request.features)
			validate(option);
		for (const auto& option : request.proposal_options)
			validate(option);
	}
	if (request.runtime == "shared" && request.static_runtime)
		request.error = "shared runtime conflicts with static link flags";
	if (request.runtime != "auto" && request.engine == "native")
		request.error = "--runtime requires the hosted backend";
	if ((request.portable || request.safety_report) && request.safety.empty())
		request.safety = "strict";
	if ((request.portable || request.safety_report) && request.safety == "legacy")
		request.error = "safety options require strict or verified mode";
	if (!request.safety.empty() && request.safety != "legacy")
	{
		if (request.c_input)
			request.error = "the CXC safety subset requires C++ source";
		if (request.engine == "native" && (request.safety != "strict" || request.portable ||
				request.primary_emits || request.interpret || request.compile_device != "cpu"))
			request.error = "Native Strict currently supports CPU C++ source compilation only, not verified, portable, interpretation or primary views";
		if (request.no_defaults)
			request.error = "pass strict compile arguments directly";
		for (const auto& f : request.rest)
			if (f == "-w" || f == "-fwrapv" || f == "-ffast-math" || f == "-Ofast" || begins(f, "-fno-cx-") ||
				f == "-fno-strict-overflow" || f == "-fno-threadsafe-statics" || f == "-fpermissive" ||
				f == "-fpreprocessed" || f == "-Wno-error" ||
				(begins(f, "-Wno-error=") && f != "-Wno-error=date-time") || begins(f, "-fno-sanitize") ||
				begins(f, "-fplugin") || begins(f, "-specs") || begins(f, "-fcx-safety=") ||
				begins(f, "-U__CXC_STRICT__") || begins(f, "-D__CXC_STRICT__") || begins(f, "-D_GLIBCXX_ASSERTIONS") ||
				begins(f, "-U_GLIBCXX_ASSERTIONS"))
				request.error = "incompatible safety override: " + f;
	}
}

Strings command(const std::string& engine, Request& request)
{
	const bool native = request.engine == "native";
	Strings args(1, engine);
	if (native && request.compile_device_explicit)
	{
		args.push_back("--compile-device=" + request.compile_device);
		if(request.json && request.compile_device!="cpu" && std::find(request.rest.begin(),request.rest.end(),"--stats")==request.rest.end())
			args.push_back("--stats");
	}
	if (request.standard.empty() && !request.c_input && !request.no_defaults)
		request.standard = request.features.empty() ? "c++23" : "c++29";
	if (!request.standard.empty())
		args.push_back("-std=" + request.standard);
	args.push_back("-D__CXC__=100");
	args.push_back(native ? "-D__CXC_NATIVE__=1" : "-D__CXC_HOSTED__=1");
	driver::append_linked_gnu_sysroot(native,engine,request.rest,args,request.error);
	// A relocatable SDK can provide newer ABI symbols than the system loader.
	// Avoid embedding an absolute build-machine RUNPATH into ordinary programs.
	if (!native && !request.compile_only && !request.static_runtime && !request.c_input &&
		(request.runtime == "static" ||
			(request.runtime == "auto" && !request.skip_runtime && !request.no_defaults && !request.rest.empty())))
	{
		args.push_back("-static-libstdc++");
#if defined(_WIN32) || defined(CXC_CROSS_MINGW)
		args.push_back("-static-libgcc");
		// The Windows GNU runtime also uses winpthreads. Scope archive
		// selection to that import and restore the user's link mode.
		args.push_back("-Wl,--push-state,-Bstatic,--whole-archive,-lwinpthread,--pop-state");
#endif
	}
	if (request.runtime == "freestanding")
	{
		args.push_back("-ffreestanding");
		args.push_back("-nostdlib");
		args.push_back("-fno-stack-protector");
		if (!request.c_input)
		{
			args.push_back("-fno-exceptions");
			args.push_back("-fno-rtti");
			if (!native && !request.no_cxx_headers)
			{
				// Resolve the standard header overlay relative to the selected
				// engine. Hosted compilation never sees these replacements.
				const auto slash = engine.find_last_of("/\\");
				const auto bin = slash == std::string::npos ? "." : engine.substr(0, slash);
				args.push_back("-isystem");
				args.push_back(bin + "/../include/c++/17.0.0/cxlib");
			}
		}
#if !defined(_WIN32) && !defined(CXC_CROSS_MINGW)
		if (!request.compile_only && !request.static_runtime)
			args.push_back("-static");
#endif
	}
	args.insert(args.end(), request.features.begin(), request.features.end());
	if (request.interpret) args.push_back("-g");
	request.frontend_rest_offset = args.size();
	args.insert(args.end(), request.rest.begin(), request.rest.end());
	// Resolve the hosted extensions after user objects. MinGW C++23 print
	// references the terminal helpers here. The linker extracts only needed
	// objects. Keep partial links, foreign sysroots and freestanding links bare.
	if (!native && !request.c_input && !request.compile_only && !request.no_defaults && !request.skip_runtime &&
		request.runtime != "freestanding" && !request.rest.empty() &&
		std::find(request.rest.begin(), request.rest.end(), "-lstdc++exp") == request.rest.end())
		args.push_back("-lstdc++exp");
	if (!request.safety.empty() && request.safety != "legacy")
	{
		args.push_back("-fcx-safety=" + request.safety);
		if (request.portable)
			args.push_back("-fcx-portable");
		if (!native) {
		const char* checks[] = { "-D_GLIBCXX_ASSERTIONS=1", "-D__CXC_STRICT__=1", "-Werror=uninitialized",
			"-Werror=maybe-uninitialized", "-Werror=return-type", "-Werror=return-local-addr", "-Werror=conversion",
			"-Werror=sign-conversion", "-Werror=div-by-zero", "-Werror=array-bounds", "-Werror=shift-count-overflow",
			"-Werror=shift-count-negative", "-Werror=sequence-point", "-Werror=overflow", "-Werror=use-after-free",
			"-Wuse-after-free=3", "-Werror=dangling-pointer", "-Wdangling-pointer=2", "-Werror=dangling-reference",
			"-Werror=delete-non-virtual-dtor", "-Werror=attributes", "-Werror=class-memaccess",
			"-Werror=mismatched-new-delete" };
		for (const char* check : checks)
			if (std::find(args.begin(), args.end(), check) == args.end())
				args.push_back(check);
		}
	}
	if (request.runtime == "freestanding" && !request.compile_only)
	{
		if (!request.custom_entry)
		{
#if defined(_WIN32) || defined(CXC_CROSS_MINGW)
			// Keep the platform CRT's public TLS symbols out of libcxcrt.a.
			// Only the standalone link owns the PE TLS directory and initializer.
			args.push_back("-Wl,-u,mainCRTStartup,-e,mainCRTStartup,--wrap=__main");
			args.push_back("-Wl,-u,cxcrt_tls_directory,--defsym,_tls_used=cxcrt_tls_directory,"
						   "--defsym,_tls_index=cxcrt_tls_index");
#else
			args.push_back("-Wl,-u,_start,--eh-frame-hdr");
#endif
		}
		args.push_back("-Wl,--start-group");
		for (const char* name : kStandalone)
			args.push_back(std::string("-l") + name);
		args.push_back("-lgcc");
#if defined(_WIN32) || defined(CXC_CROSS_MINGW)
		args.push_back("-lsynchronization");
		args.push_back("-lkernel32");
		args.push_back("-lbcrypt");
#endif
		args.push_back("-Wl,--end-group");
	}
	return args;
}

// Return the length of one Unicode scalar value, rejecting overlong forms,
// surrogate code points and incomplete sequences.
using ::cxc::support::quoted;


using ::cxc::support::FactRecords;

// During bootstrapping the same driver source may be linked to a previous
// generation of GCC. Advertise optional output only for a matching frontend.
// The distribution already pins the source and the installed compiler files.
struct FrontendReports
{
	bool diagnostics = false;
	bool overloads = false;
};

FrontendReports frontend_reports(const std::string& self)
{
	if (!hosted())
		return {};
	const size_t slash = self.find_last_of("/\\");
	const std::string dir = slash == std::string::npos ? "." : self.substr(0, slash);
	for (const char* layout : { "/../share/cxc/gcc-source.json", "/../lib/cxc/gcc/share/cxc/gcc-source.json" })
	{
		const std::string path = dir + layout;
#ifdef _WIN32
		FILE* raw = _wfopen(wide(path).c_str(), L"rb");
#else
		FILE* raw = std::fopen(path.c_str(), "rb");
#endif
		if (!raw)
			continue;
		char buffer[16384];
		const size_t n = std::fread(buffer, 1, sizeof buffer, raw);
		std::fclose(raw);
		std::string manifest(buffer, n);
		FrontendReports result;
		result.diagnostics = manifest.find("\"gcc/cxc-diagnostic-facts.inc\"") != std::string::npos &&
			manifest.find("\"patches/11-gcc17-diagnostic-facts.patch\"") != std::string::npos;
		result.overloads = result.diagnostics && manifest.find("\"gcc/cxc-overload.inc\"") != std::string::npos &&
			manifest.find("\"patches/13-gcc17-overload-query.patch\"") != std::string::npos;
		return result;
	}
	return {};
}

bool read_bytes(FILE* file, std::string& data)
{
	if (std::fseek(file, 0, SEEK_SET))
		return false;
	char buffer[32768];
	while (size_t n = std::fread(buffer, 1, sizeof(buffer), file))
		data.append(buffer, n);
	return std::feof(file) && !std::ferror(file);
}

void print_stream(const char* name, const std::string& data)
{
    (void)cxc::support::write_compile_stream(byte_output::stdout_sink(),name,data);
}

using cxc::support::device_counter;

std::string device_word(const std::string& line,const char* field)
{
    auto at=line.find(field);
    if(at==std::string::npos) return {};
    at+=std::strlen(field);
    const auto end=line.find_first_of(" \r\n",at);
    return line.substr(at,end==std::string::npos?std::string::npos:end-at);
}

struct DeviceObservation
{
    const char* stage;
    unsigned long long cpu,gpu,fallback,original_cpu,index_offset_bits,pc64_cpu,pc64_gpu;
    std::string architecture;
};

void print_device_observations(const Request& request,const std::string& stream)
{
    std::vector<DeviceObservation> rows;
    if(request.engine=="native")
    {
        std::size_t at=0;
        while(at<stream.size())
        {
            const auto newline=stream.find('\n',at);
            const auto stop=newline==std::string::npos?stream.size():newline;
            const auto line=stream.substr(at,stop-at);
            DeviceObservation value{};
            if(begins(line,"cppgm compile stats ") &&
                device_counter(line," device_leaf_cpu=",value.cpu) &&
                device_counter(line," device_leaf_gpu=",value.gpu) &&
                device_counter(line," device_leaf_fallbacks=",value.fallback))
                value.stage="native-leaf-object";
            else if(begins(line,"aarch64 leaf stage: ") &&
                device_counter(line," cpu=",value.cpu) &&
                device_counter(line," gpu=",value.gpu) &&
                device_counter(line," fallback=",value.fallback))
                value.stage="native-leaf-object";
            else if(begins(line,"cppgm archive dispatch: ") &&
                device_counter(line," cpu_queries=",value.cpu) &&
                device_counter(line," gpu_queries=",value.gpu) &&
                device_counter(line," original_cpu_queries=",value.original_cpu) &&
                device_counter(line," fallback=",value.fallback))
            {
                value.stage="native-link-archives";
                (void)device_counter(line," index_offset_bits=",value.index_offset_bits);
            }
            else if(begins(line,"cppgm symbol dispatch: ") &&
                device_counter(line," cpu_names=",value.cpu) &&
                device_counter(line," gpu_names=",value.gpu) &&
                device_counter(line," fallback=",value.fallback))
            {
                value.stage="native-link-symbols";
                value.architecture=device_word(line," architecture=");
            }
            else if(begins(line,"cppgm relocation dispatch: ") &&
                device_counter(line," numeric_cpu=",value.cpu) &&
                device_counter(line," numeric_gpu=",value.gpu) &&
                device_counter(line," fallback_sections=",value.fallback))
            {
                value.stage="native-link-relocations";
                (void)device_counter(line," pc64_cpu=",value.pc64_cpu);
                (void)device_counter(line," pc64_gpu=",value.pc64_gpu);
            }
            if(value.stage)rows.push_back(value);
            at=newline==std::string::npos?stream.size():newline+1;
        }
    }
    (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"compileDeviceReport\":{\"gpuStageBuilt\":",
            (gpu_stage_built()?"true":"false"),
            ",\"observationStatus\":",
            quoted(request.engine!="native"?"hosted-cpu":rows.empty()?"unreported":"observed"),
            ",\"observations\":[");
    for(std::size_t i=0;i<rows.size();++i)
    {
        if(i)(void)byte_output::write_report(byte_output::stdout_sink(),
            ',');
        const auto& row=rows[i];
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            "{\"stage\":",
            quoted(row.stage),
            ",\"cpu\":",
            row.cpu,
            ",\"gpu\":",
            row.gpu,
            ",\"fallbacks\":",
            row.fallback) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"originalCpu\":",
            row.original_cpu));
        if(row.index_offset_bits) (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"indexOffsetBits\":",
            row.index_offset_bits);
        if(!row.architecture.empty()) (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"architecture\":",
            quoted(row.architecture));
        if(std::string(row.stage)=="native-link-relocations")
            (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"pc64Cpu\":",
            row.pc64_cpu,
            ",\"pc64Gpu\":",
            row.pc64_gpu);
        (void)byte_output::write_report(byte_output::stdout_sink(),
            '}');
    }
    (void)byte_output::write_report(byte_output::stdout_sink(),
            "]}");
}

struct Compilation
{
	Request request;
	Capture capture;
	unsigned long exit_code;
	const char* skip;
	std::string out, err, diagnostics, error;
	const char* facts_status;
	bool capability;

	Compilation(const Request& request, const std::string& self)
		: request(request), exit_code(2), skip(nullptr), error(request.error), facts_status("driver-error"),
		  capability(request.engine == "gcc" && frontend_reports(self).diagnostics)
	{}

	const char* skip_facts(const Request& request) const
	{
		if (request.engine != "gcc")
			return "native";
		if (request.external_facts)
			return "external";
		if (!capability)
			return "unavailable";
		if (request.no_defaults)
			return "response-file";
		if (request.c_input)
			return "non-cxx";
		if (request.end_options)
			return "end-of-options";
		if (request.inputs != 1)
			return request.inputs ? "multiple-inputs" : "no-input";
		return nullptr;
	}

	void collect(const Capture& capture)
	{
		FILE* file = Capture::file(capture.facts_path(), false);
		if (!file)
		{
			facts_status = "not-produced";
			return;
		}
		bool read = read_bytes(file, diagnostics);
		std::fclose(file);
		if (!read || !FactRecords(diagnostics).valid())
		{
			diagnostics.clear();
			facts_status = "invalid";
			return;
		}
		if (!cxc::support::join_diagnostic_records(diagnostics))
		{
			diagnostics.clear();
			facts_status = "invalid";
			return;
		}
		facts_status = "captured";
	}

	bool prepare(const Strings& args)
	{
		if (!error.empty())
			return false;
		if (args.size() == 1 + request.json_positions.size())
		{
			error = "no input files";
			return false;
		}
		if (!capture.prepare())
		{
			error = "cannot create private compiler output files";
			return false;
		}
		skip = skip_facts(request);
		return true;
	}

	void finish()
	{
		if (!read_bytes(capture.out, out) || !read_bytes(capture.err, err))
			error = "cannot read the captured compiler output";
		else if (skip)
			facts_status = skip;
		else
			collect(capture);
	}

#ifdef _WIN32
	void execute(const Strings& args, const std::string& self)
	{
		if (!absolute_program(self))
		{
			error = "cannot resolve the current compiler executable";
			return;
		}
		Strings child(1, self);
		if (!skip)
			child.push_back("-fcx-diagnostic-facts=" + capture.facts_path());
		// Only drop driver switches. A value of -o or -Xlinker can
		// legitimately be spelled --json. Keep the original ordering.
		size_t next = 0;
		for (size_t i = 1; i < args.size(); ++i)
			if (next < request.json_positions.size() && request.json_positions[next] == i)
				++next;
			else
				child.push_back(args[i]);
		if (!run_child(child, capture, exit_code))
		{
			error = "cannot launch or wait for the compiler";
			return;
		}
		finish();
	}
#elif defined(__GLIBC__)
	Redirect redirect;

	// glibc supplies the actual exit status on both return from main and
	// GNU driver's early exit calls (e.g. -dumpmachine). This callback owns
	// the complete state. It never re-enters exit or references run's stack.
	static void complete(int code, void* user)
	{
		std::unique_ptr<Compilation> result(static_cast<Compilation*>(user));
		result->exit_code = static_cast<unsigned char>(code);
		if (result->redirect.restore())
			result->finish();
		else
			result->error = "cannot restore the compiler output streams";
		result->report();
		std::cout.flush();
	}

	bool arm(Strings& cmd)
	{
		if (!skip)
			cmd.insert(cmd.begin() + 1, "-fcx-diagnostic-facts=" + capture.facts_path());
		if (redirect.start(capture) && !on_exit(complete, this))
			return true;
		redirect.restore();
		error = "cannot register compiler output capture";
		return false;
	}
#endif

	int report()
	{
		// Close and unlink private files before the consumer can close
		// its pipe while reading a large result.
		capture.cleanup();
		(void)(byte_output::write_report(byte_output::stdout_sink(),
            "{\"schema\":\"cxc.compile.v1\",\"ok\":",
            (exit_code || !error.empty() ? "false" : "true"),
            ",\"exitCode\":",
            exit_code,
            ",\"backend\":",
            quoted(request.engine),
            ",\"compileDeviceRequested\":",
            quoted(request.compile_device)) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"compileDevicePath\":",
            quoted(request.engine != "native" ? "hosted-cpu" : request.compile_device == "cpu" ? "native-cpu" : "native-byte-classification"),
            ",\"standard\":",
            quoted(request.standard),
            ",\"runtime\":",
            quoted(request.runtime),
            ",\"diagnosticFacts\":",
            (capability ? "\"cxc.diagnostic-facts.v1\"" : "null")) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"factsStatus\":",
            quoted(facts_status),
            ",\"diagnostics\":[",
            diagnostics,
            ']'));
		if (!error.empty())
			(void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"error\":",
            quoted(error));
		print_device_observations(request,err);
		print_stream("stdout", out);
		print_stream("stderr", err);
		(void)byte_output::write_report(byte_output::stdout_sink(),
            "}\n");
		return static_cast<int>(exit_code);
	}
};

void describe_target_selection(const Request& request)
{
	(void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"targetSelection\":{\"requested\":");
	if (request.requested_targets.empty())
		(void)byte_output::write_report(byte_output::stdout_sink(),
            "null");
	else
		(void)byte_output::write_report(byte_output::stdout_sink(),
            quoted(request.requested_targets.back()));
#ifndef CXC_CROSS_MINGW
	if (request.engine == "native" && !request.no_defaults && !request.target_modifier_opaque)
	{
		native::Target selected = native::host_target();
		if (request.requested_targets.empty() || native::parse_target(request.requested_targets.back(), selected))
		{
			const auto layout = target_model::data_layout(selected);
			(void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"selected\":",
            quoted(native::target_name(selected)),
            ",\"origin\":",
            quoted(request.requested_targets.empty() ? "sdk-default" : "explicit"),
            ",\"reason\":",
            quoted(request.requested_targets.empty() ? "native-host-target" : "native-target-parser"),
            ",\"status\":\"known\",\"pointerBytes\":",
            unsigned(layout.pointer_bytes)) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"longBytes\":",
            unsigned(layout.long_bytes),
            "}"));
			return;
		}
	}
#endif
	const char* reason = request.engine != "native" ? "hosted-target-delegated" :
		request.no_defaults ? "opaque-response-file" :
		request.target_modifier_opaque ? "target-modifier-unresolved" : "target-unavailable";
	(void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"selected\":null,\"origin\":null,\"reason\":",
            quoted(reason),
            ",\"status\":\"unknown\"}");
}

void describe(const Request& request, const Strings& argv, const std::string& self)
{
	const auto reports = request.engine == "gcc" ? frontend_reports(self) : FrontendReports{};
	(void)(byte_output::write_report(byte_output::stdout_sink(),
            "{\"schema\":\"cxc.driver.v1\",\"driver\":\"cxc\",\"version\":",
            quoted(kVersion),
            ",\"upstream\":",
            quoted(kUpstream),
            ",\"backend\":",
            quoted(request.engine),
            ",\"backendSelection\":{\"requested\":",
            quoted(request.engine_requested)) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"selected\":",
            quoted(request.engine),
            ",\"origin\":",
            quoted(request.engine_origin),
            ",\"reason\":",
            quoted(request.engine_reason),
            "}",
            ",\"compileDeviceRequested\":") &&
        byte_output::write_report(byte_output::stdout_sink(),
            quoted(request.compile_device),
            ",\"compileDevicePath\":",
            quoted(request.engine != "native" ? "hosted-cpu" : request.compile_device == "cpu" ? "native-cpu" : "native-byte-classification"),
            ",\"gpuStageBuilt\":",
            (gpu_stage_built() ? "true" : "false"),
            ",\"compileDeviceStages\":",
            (request.engine == "native" && request.compile_device != "cpu" ? "[\"byte-classification\",\"native-leaf-object\",\"native-link-archives\",\"native-link-symbols\",\"native-link-relocations\"]" : "[]"),
            ",\"inProcess\":true,\"gnuDriver\":") &&
        byte_output::write_report(byte_output::stdout_sink(),
            (hosted() ? "\"17-20261213\"" : "null"),
            ",\"runtime\":",
            quoted(request.runtime),
            ",\"standard\":",
            quoted(request.standard),
            ",\"executable\":",
            quoted(self),
            ",\"argv0\":") &&
        byte_output::write_report(byte_output::stdout_sink(),
            quoted(argv.front()),
            ",\"safety\":",
            quoted(request.safety.empty() ? "legacy" : request.safety),
            ",\"safetyFrontend\":",
            (request.engine == "native" ? "\"cxc.native.safety.v1\"" : "\"cxc.safety.v1\""),
            ",\"frontend\":",
            quoted(request.engine == "native" ? "CXCfronted" : "GNU C++ frontend"),
            ",\"safetyScope\":") &&
        byte_output::write_report(byte_output::stdout_sink(),
            (request.engine == "native" ? "\"native-runtime-scope-v1\"" : "\"hosted-subset\""),
            ",\"fullStrict\":false",
            ",\"diagnosticFacts\":",
            (reports.diagnostics ? "\"cxc.diagnostic-facts.v1\"" : "null"),
            ",\"overloadReport\":",
            (reports.overloads ? "\"cxc.overload.v1\"" : "null")));
#ifdef CXC_CROSS_MINGW
	(void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"target\":\"x86_64-w64-mingw32\",\"cross\":true");
#endif
	(void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"draft\":\"C++29\",\"conformance\":\"partial\"",
            ",\"available\":",
            (request.engine == "native" || hosted() ? "true" : "false"),
            ",\"dialects\":[\"c++11\",\"c++14\",\"c++17\",\"c++20\",\"c++23\",\"c++26\",\"c++29\"]",
            ",\"experimental\":",
            (request.engine == "native" ? "[]" : "[\"reflection\",\"contracts\",\"modules\",\"pattern-matching\"]"),
            ",\"linker\":",
            (request.compile_only                ? "null"
						 : request.internal_link      ? "\"cxclinker\""
						 : request.engine == "native" ? "\"native-auto\""
													  : "\"gnu\"")) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"runtimeLibraries\":["));
	if (request.runtime == "freestanding" && !request.compile_only)
	{
		bool first = true;
		for (const char* name : kStandalone)
		{
			(void)byte_output::write_report(byte_output::stdout_sink(),
            (first ? "" : ","),
            quoted(name));
			first = false;
		}
	}
	(void)byte_output::write_report(byte_output::stdout_sink(),
            "]");
#ifdef __linux__
    native::Target link_target=native::host_target();
    const bool known_target=!request.no_defaults && !request.target_modifier_opaque &&
        (request.requested_targets.empty() || native::parse_target(request.requested_targets.back(),link_target));
    if(request.engine=="native" && request.compile_device=="cpu" && known_target && link_target==native::Target::Linux)
        (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"linkProofScope\":\"native-link-scope-v1\"");
#if defined(__x86_64__) && !defined(CXC_CROSS_MINGW)
    if(request.engine=="native" && request.compile_device=="cpu" && known_target &&
       link_target==native::Target::Linux && native::host_target()==native::Target::Linux)
        (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"sdkDiscoverySchema\":\"cxc.native-sdk-discovery.v1\",\"sdkAssemblyScope\":\"native-sdk-components-v1\",\"corePackagingScope\":\"native-core-package-v1\",\"systemFoundationScope\":\"native-system-foundation-v1\",\"networkFoundationScope\":\"native-loopback-foundation-v1\",\"freestandingErrnoScope\":\"native-freestanding-errno-v1\",\"freestandingRuntimeScope\":\"native-freestanding-runtime-v1\",\"freestandingCstdlibScope\":\"native-freestanding-cstdlib-v1\",\"freestandingOutputScope\":\"native-freestanding-output-v1\",\"freestandingStringScope\":\"native-owned-char-string-v1\",\"freestandingFunctionalScope\":\"native-owning-functional-v2\",\"freestandingVectorScope\":\"native-finite-vector-v1\",\"freestandingPlatformScope\":\"native-linux-platform-paths-v13\",\"freestandingProcessScope\":\"native-pinned-sibling-process-v1\",\"freestandingMemoryScope\":\"native-selected-allocation-v1\",\"freestandingStdexceptScope\":\"native-finite-stdexcept-v1\",\"freestandingWorkerScope\":\"native-joinable-worker-v4\",\"freestandingSystemErrorScope\":\"native-selected-system-error-v1\",\"freestandingFsPathsScope\":\"native-counted-fs-paths-v4\",\"cpp2FrontendScope\":\"native-cpp2-scalar-v1\",\"moduleProviderScope\":\"native-module-provider-v1\",\"moduleImporterScope\":\"native-module-importer-v1\",\"moduleBatchScope\":\"native-module-batch-v1\",\"ordinaryModuleScope\":\"native-ordinary-module-v1\",\"strictModuleProgramScope\":\"native-strict-module-program-v1\",\"strictModuleChainScope\":\"native-strict-module-chain-v1\",\"strictModuleGroupsScope\":\"native-strict-module-source-groups-v1\",\"tuDependencyScope\":\"native-tu-dependencies-v1\",\"typedFactsScope\":\"native-typed-facts-v1\",\"impactFactsScope\":\"ordinary-tu-v1\",\"diagnosticFactsScope\":\"native-production-diagnostics-v1\",\"ownershipSummaryScope\":\"native-interprocedural-ownership-v1\",\"nativeRuntimeObligationScope\":\"native-selected-runtime-obligations-v1\",\"strictRuleScope\":\"native-language-rules-v1\",\"coreUnionScope\":\"native-core-active-union-v1\",\"coreArrayScope\":\"native-core-fixed-array-v1\",\"coreByteScope\":\"native-core-byte-array-v1\",\"coreTlsScope\":\"native-private-scalar-tls-v1\",\"coreWideScalarScope\":\"native-lp64-unsigned-distance-v1\",\"coreWideNarrowingScope\":\"native-lp64-guarded-u32-v1\",\"coreMutableBoolScope\":\"native-same-tu-mutable-bool-v1\",\"coreArrayViewScope\":\"native-same-tu-readonly-byte-view-v1\",\"coreWideAdditionScope\":\"native-lp64-ptrdiff-guarded-addition-v1\",\"coreSignedDescriptorScope\":\"native-lp64-guarded-descriptor-result-v1\",\"coreInputRangeScope\":\"native-lp64-guarded-input-range-v1\",\"coreEnumScope\":\"native-same-tu-u8-enum-v1\",\"coreTypeOnlyTemplateScope\":\"native-type-identity-patterns-v1\",\"coreInertByteRecordScope\":\"native-inert-byte-record-layout-v1\",\"coreInertOpaqueScope\":\"native-inert-opaque-record-identity-v1\",\"coreStaticScalarMemberScope\":\"native-static-scalar-member-v1\"");
#endif
#endif
	describe_target_selection(request);
	(void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"argv\":[");
	for (size_t i = 0; i < argv.size(); ++i)
		(void)byte_output::write_report(byte_output::stdout_sink(),
            (i == 0 ? "" : ","),
            quoted(argv[i]));
	(void)byte_output::write_report(byte_output::stdout_sink(),
            "]}\n");
}

const char kInterpretUsage[] =
	"Usage: cxc interpret [compiler options] input... [-- program-args...]\n"
	"  --entry NAME --arg KIND:VALUE (repeatable): typed scalar entry\n"
	"  --argv [--program-name NAME] [--program-arg ARG]: explicit owned main argv\n"
	"  --max-steps N, --max-depth N, --max-memory N, --max-objects N,\n"
	"  --max-output N, --max-input N: interpreter budgets\n"
	"  --json, --print-plan, --version: report, query plan, query capabilities\n"
	"  -- separates literal program arguments; mutually exclusive with typed --arg.\n";

const char kEmitUsage[] = "Usage: cxc emit <ast|types|semantics|editor-facts|lowir> input... [-o output]\n"
	"  ast, types, semantics, lowir: specify -o FILE.\n"
	"  editor-facts: one input; defaults to stdout, or specify -o FILE.\n"
	"  All kinds preserve the existing --emit-KIND output format.\n";

const char kUsage[] = "Usage: cxc [options] input... [-o output]\n"
                      "       cxc sdk inspect --root PREFIX --target linux-x64 --json [--component core|modules|core-headers|core-module|system|network|freestanding-errno|freestanding-stdio|freestanding-headers|freestanding-runtime]\n"
					  "       cxc plan [driver options] input... [--json]\n"
					  "       cxc emit <ast|types|semantics|editor-facts|lowir> input... [-o output]\n"
					  "       cxc interpret input... [-- program-args...]\n"
					  "  --interpret | --mode=interpret  native lowering to LowIR and bounded interpretation\n"
					  "  --interpret-entry=NAME          explicit LowIR function entry (default main)\n"
					  "  --interpret-arg=KIND:VALUE       explicit typed scalar entry argument (repeatable)\n"
					  "  --interpret-argv                owned main(int,char**) program arguments\n"
					  "  --interpret-program-arg=TEXT    repeat program arguments; requires --interpret-argv\n"
					  "  --interpret-program-name=TEXT   override argv[0] (default source filename)\n"
					  "  --interpret-max-steps=N         interpreter instruction budget\n"
					  "  cxc repl [--jsonl] [--script FILE]  persistent scalar interpreter session\n"
					  "  --compile-device=cpu|gpu|auto    compiler execution device (native byte classification)\n"
#ifdef CXC_CROSS_MINGW
					  "  --backend=gcc                   Windows x64 cross compiler for Linux x64\n"
#else
					  "  --backend=auto|native|gcc        select the compiler engine\n"
					  "  --linker=cxclinker              native in-process link (also --internal-link)\n"
					  "  --emit-ast|--emit-types|--emit-semantics|--emit-editor-facts|--emit-lowir  native compiler views\n"
					  "  --compile-facts FILE            native LowIR analysis sidecar (legacy --emit-compile-facts=FILE)\n"
					  "  --emit-program-facts=FILE       ordinary selected two-source full-LTO preopt Program sidecar\n"
					  "  --link-facts FILE               native ELF linker facts sidecar (legacy --emit-link-facts=FILE)\n"
                      "  --native-header-batch=DIR       process independent CPU actions sharing common includes\n"
                      "  --native-analysis-facts=FILE    record ordinary analysis observations with -fsyntax-only\n"
                      "  --native-analysis-completion    attest completion for identical C++29 inputs only\n"
                      "  --module-ordinary               source-backed Linux x86-64 C++20+ module action (-c)\n"
                      "  --module-provider=NAME --module-bmi=FILE --module-facts=FILE  publish a primary interface\n"
                      "  --module-import=NAME=FILE       select a direct BMI (repeat for each named import)\n"
                      "  --module-query-facts=FILE       observe ordinary semantic queries (no reuse)\n"
                      "  --strict-provider=FILE --strict-provider-dir=DIR  prove a counted-text provider and its forwarder together\n"
                      "  --module-recheck-private=ID --module-recheck-facts=FILE  two rounds, read 2 and LF on stdin\n"
                      "  --module-import-facts=FILE      ordinary consumer receipt (without --module-provider)\n"
                      "  --native-shared-library=FILE    explicit Linux x86-64 C ABI function provider (repeatable)\n"
                      "  --native-library-path=DIR       absolute Linux loader path for those providers\n"
#endif
					  "  -std=c++23|c++26|c++29          select a dialect (default c++23, 29 is a working draft)\n"
					  "  -std=c90|c99|c11|c17|c23        native C dialect (interpret .c defaults to c23)\n"
					  "  --safety=legacy|strict|verified (also --strict|--verified) [--portable]\n"
					  "                                  enforce the CXC safety subset\n"
					  "  --safety-report=FILE             write compiler safety events as JSON lines\n"
					  "  --experimental[=features]       reflection,contracts,pattern-matching. Modules are opt-in.\n"
					  "  --runtime=auto|static|shared    hosted C++ runtime (auto uses static for executables)\n"
					  "  --runtime=freestanding          cxlibc, cxlibcpp, cxcabi, cxcrt, cxcunwind\n"
					  "  --json                          compile and report one cxc.compile.v1 result\n"
					  "  -fcx-overload-report=FILE       record C++ lookup and ranking decisions for one input\n"
					  "  --print-plan [--json]           show the exact selected command without compiling\n"
					  "  --version [--json]              identify CXC and the selected compiler\n";

// Dedicated explicit Native query. Never run the normal backend chooser,
// load a compiler frontend, probe PATH for toolchains or imply SDK install.
int sdk_inspect(const Strings& raw)
{
    auto fail=[](const std::string& error) {cxc::driver_error(error);return 2;};
    if(raw.size()<3 || raw[2]!="inspect") return fail("sdk requires the inspect command");
    if(raw.size()==4 && (raw[3]=="--help" || raw[3]=="-h")) {
        (void)byte_output::write_report(byte_output::stdout_sink(),
            "Usage: cxc sdk inspect --root PREFIX --target linux-x64 --json [--component core|modules|core-headers|core-module|system|network|freestanding-errno|freestanding-stdio|freestanding-headers|freestanding-runtime]\n");
        return 0;
    }
    std::string root,requested,selection;bool json=false;
    for(size_t i=3;i<raw.size();++i) {
        const auto& arg=raw[i];
        if(arg=="--json") {
            if(json) return fail("duplicate SDK --json option");
            json=true;
        } else if(arg=="--root" || arg=="--target" || arg=="--component") {
            auto& value=arg=="--root"?root:arg=="--target"?requested:selection;
            if(!value.empty()) return fail("duplicate SDK "+arg+" option");
            if(i+1>=raw.size() || raw[i+1].empty() || raw[i+1].rfind("--",0)==0)
                return fail("missing value for SDK "+arg);
            value=raw[++i];
        } else return fail("unsupported SDK inspect option: "+arg);
    }
    if(root.empty() || requested.empty() || !json)
        return fail("SDK inspect requires explicit --root, --target and --json");
    if(requested!="linux-x64") return fail("unsupported Native SDK target: "+requested);
    if(!selection.empty() && selection!="core" && selection!="modules" && selection!="core-headers" && selection!="core-module" && selection!="system" && selection!="network" && selection!="freestanding-errno" && selection!="freestanding-stdio" && selection!="freestanding-headers" && selection!="freestanding-runtime")
        return fail("unsupported Native SDK component: "+selection);
#if defined(__linux__) && defined(__x86_64__) && !defined(CXC_CROSS_MINGW)
    const auto target=native::host_target();
    const auto target_info=target_model::describe(target);
    const auto abi=target_model::cxx_abi(target);
    if(target!=native::Target::Linux ||
       target_info.architecture!=target_model::Architecture::X86_64 ||
       target_info.environment!=target_model::Environment::Linux ||
       target_info.object_format!=target_model::ObjectFormat::Elf ||
       target_info.calling_convention!=target_model::CallingConvention::SysVAmd64 ||
       target_info.layout.pointer_bytes!=8 || target_info.layout.long_bytes!=8 ||
       abi.word_bytes!=8)
        return fail("native SDK target is not supported by this CXC build");
    const auto discovered=driver::discover_native_sdk(root,kVersion,false,selection=="modules",selection=="core-headers",selection=="core-module",selection=="system",selection=="network",selection=="freestanding-errno",selection=="freestanding-stdio"||selection=="freestanding-runtime",selection=="freestanding-headers"||selection=="freestanding-runtime");
    if(!discovered.accepted()) return fail(discovered.error);
    (void)(byte_output::write_report(byte_output::stdout_sink(),
            "{\"schema\":\"cxc.native-sdk-discovery.v1\",\"scope\":\"native-sdk-layout-v1\","
                 "\"accepted\":true,\"backend\":\"native\",\"frontend\":\"CXCfronted\","
                 "\"assemblyScope\":\"native-sdk-components-v1\",\"profile\":",
            quoted(discovered.profile),
            ",\"version\":",
            quoted(kVersion),
            ",\"host\":\"linux\",\"target\":\"linux-x64\",\"triple\":\"x86_64-pc-linux-gnu\","
                 "\"abi\":\"x86-64-sysv-itanium\",\"objectFormat\":\"elf64\",\"pointerBytes\":",
            unsigned(target_info.layout.pointer_bytes),
            ",\"longBytes\":",
            unsigned(target_info.layout.long_bytes)) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"root\":",
            quoted(discovered.root),
            ",\"manifest\":",
            quoted(discovered.manifest),
            ",\"driver\":",
            quoted(discovered.driver),
            ",\"sysroot\":",
            quoted(discovered.sysroot)) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"driverIdentity\":\"same-file\",\"installedComponents\":[\"core\"",
            (discovered.modules_installed?",\"modules\"":""),
            (discovered.core_headers_installed?",\"core-headers\"":""),
            (discovered.core_module_installed?",\"core-module\"":""),
            (discovered.system_installed?",\"system\"":""),
            (discovered.network_installed?",\"network\"":""),
            (discovered.errno_installed?",\"freestanding-errno\"":""),
            (discovered.stdio_installed?",\"freestanding-stdio\"":"")) &&
        byte_output::write_report(byte_output::stdout_sink(),
            (discovered.freestanding_headers_installed?",\"freestanding-headers\"":""),
            (discovered.cstdlib_installed?",\"freestanding-cstdlib\"":""),
            (discovered.output_installed?",\"freestanding-output\"":""),
            (discovered.string_installed?",\"freestanding-string\"":""),
            (discovered.functional_installed?",\"freestanding-functional\"":""),
            (discovered.vector_installed?",\"freestanding-vector\"":""),
            (discovered.platform_installed?",\"freestanding-platform\"":""),
            (discovered.process_installed?",\"freestanding-process\"":"")) &&
        byte_output::write_report(byte_output::stdout_sink(),
            (discovered.memory_installed?",\"freestanding-memory\"":""),
            (discovered.stdexcept_installed?",\"freestanding-stdexcept\"":""),
            (discovered.worker_installed?",\"freestanding-worker\"":""),
            (discovered.system_error_installed?",\"freestanding-system-error\"":""),
            (discovered.fs_paths_installed?",\"freestanding-fs-paths\"":""),
            "],\"selectedComponents\":[\"core\"",
            (discovered.modules_selected?",\"modules\"":""),
            (discovered.core_headers_selected?",\"core-headers\"":""),
            (discovered.core_module_selected?",\"core-module\"":""),
            (discovered.system_selected?",\"system\"":""),
            (discovered.network_selected?",\"network\"":"")) &&
        byte_output::write_report(byte_output::stdout_sink(),
            (discovered.errno_selected?",\"freestanding-errno\"":""),
            (discovered.stdio_selected?",\"freestanding-stdio\"":""),
            (discovered.freestanding_headers_selected?",\"freestanding-headers\"":""),
            (discovered.cstdlib_selected?",\"freestanding-cstdlib\"":""),
            (discovered.output_selected?",\"freestanding-output\"":""),
            (discovered.string_selected?",\"freestanding-string\"":""),
            (discovered.functional_selected?",\"freestanding-functional\"":""),
            (discovered.vector_selected?",\"freestanding-vector\"":"")) &&
        byte_output::write_report(byte_output::stdout_sink(),
            (discovered.platform_selected?",\"freestanding-platform\"":""),
            (discovered.process_selected?",\"freestanding-process\"":""),
            (discovered.memory_selected?",\"freestanding-memory\"":""),
            (discovered.stdexcept_selected?",\"freestanding-stdexcept\"":""),
            (discovered.worker_selected?",\"freestanding-worker\"":""),
            (discovered.system_error_selected?",\"freestanding-system-error\"":""),
            (discovered.fs_paths_selected?",\"freestanding-fs-paths\"":""),
            "],\"components\":{"));
    auto component=[](const char* name,const char* kind,const std::string& path) {
        (void)byte_output::write_report(byte_output::stdout_sink(),
            quoted(name),
            ":{\"available\":true,\"kind\":",
            quoted(kind),
            ",\"path\":",
            quoted(path),
            '}');
    };
    component("driver","file",discovered.driver);(void)byte_output::write_report(byte_output::stdout_sink(),
            ',');
    component("frontend","in-process",discovered.driver);(void)byte_output::write_report(byte_output::stdout_sink(),
            ',');
    component("linker","in-process",discovered.driver);(void)byte_output::write_report(byte_output::stdout_sink(),
            ',');
    component("runtime","in-process",discovered.driver);(void)byte_output::write_report(byte_output::stdout_sink(),
            ',');
    component("sysroot","directory",discovered.sysroot);(void)byte_output::write_report(byte_output::stdout_sink(),
            ',');
    component("headers","directory",discovered.include_dir);(void)byte_output::write_report(byte_output::stdout_sink(),
            ',');
    component("libraries","archive",discovered.runtime_archive);
    if(discovered.modules_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"modules\":{\"kind\":\"native-bmi-object\",\"available\":true,\"module\":\"cx.sdk\",\"cxxEdition\":23,\"bmi\":",
            quoted(discovered.module_bmi),
            ",\"obj\":",
            quoted(discovered.module_object),
            ",\"bmiBytes\":",
            discovered.module_bmi_bytes,
            ",\"objectBytes\":",
            discovered.module_object_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"exportedFunctions\":",
            discovered.module_exports.size(),
            ",\"exportRecords\":"));
        if (!driver::write_native_module_exports_json(byte_output::stdout_sink(),discovered.module_exports)) return 1;
        (void)byte_output::write_report(byte_output::stdout_sink(),
            '}');
    }
    if(discovered.core_headers_selected) {
        (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"core-headers\":{\"kind\":\"directory\",\"available\":true,\"path\":",
            quoted(discovered.core_include_dir),
            ",\"headerFiles\":",
            discovered.core_header_files,
            ",\"headerExtentBytes\":",
            discovered.core_header_extent_bytes,
            '}');
    }
    if(discovered.core_module_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"core-module\":{\"kind\":\"native-bmi-object\",\"available\":true,\"module\":\"cx.core\",\"cxxEdition\":23,\"bmi\":",
            quoted(discovered.core_module_bmi),
            ",\"obj\":",
            quoted(discovered.core_module_object),
            ",\"bmiBytes\":",
            discovered.core_module_bmi_bytes,
            ",\"objectBytes\":",
            discovered.core_module_object_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"exportedFunctions\":",
            discovered.core_module_exports.size(),
            ",\"exportRecords\":"));
        if (!driver::write_native_module_exports_json(byte_output::stdout_sink(),discovered.core_module_exports)) return 1;
        (void)byte_output::write_report(byte_output::stdout_sink(),
            '}');
    }
    if(discovered.system_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"system\":{\"kind\":\"native-system-runtime\",\"available\":true,\"header\":",
            quoted(discovered.system_header),
            ",\"includePath\":",
            quoted(discovered.system_include_dir),
            ",\"archive\":",
            quoted(discovered.system_archive),
            ",\"headerExtentBytes\":",
            discovered.system_header_extent_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.system_archive_bytes,
            ",\"archiveMembers\":",
            discovered.system_archive_members,
            '}'));
    }
    if(discovered.errno_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-errno\":{\"kind\":\"native-freestanding-errno-runtime\",\"available\":true,\"includePath\":",
            quoted(discovered.errno_include_dir),
            ",\"archive\":",
            quoted(discovered.errno_archive),
            ",\"headerExtentBytes\":",
            discovered.errno_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.errno_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.errno_archive_bytes,
            ",\"archiveMembers\":",
            discovered.errno_archive_members,
            '}'));
    }
    if(discovered.stdio_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-stdio\":{\"kind\":\"native-freestanding-stdio-runtime\",\"available\":true,\"scope\":\"native-scoped-unbuffered-file-v1\",\"includePath\":",
            quoted(discovered.stdio_include_dir),
            ",\"archive\":",
            quoted(discovered.stdio_archive),
            ",\"headerExtentBytes\":",
            discovered.stdio_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.stdio_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.stdio_archive_bytes,
            ",\"archiveMembers\":",
            discovered.stdio_archive_members,
            '}'));
    }
    if(discovered.freestanding_headers_selected) {
        (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-headers\":{\"kind\":\"directory\",\"available\":true,\"path\":",
            quoted(discovered.freestanding_include_dir),
            ",\"headerFiles\":",
            discovered.freestanding_header_files,
            ",\"headerExtentBytes\":",
            discovered.freestanding_header_extent_bytes,
            '}');
    }
    if(discovered.cstdlib_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-cstdlib\":{\"kind\":\"native-freestanding-cstdlib-runtime\",\"available\":true,\"scope\":\"native-bounded-cstdlib-v1\",\"includePath\":",
            quoted(discovered.cstdlib_include_dir),
            ",\"archive\":",
            quoted(discovered.cstdlib_archive),
            ",\"headerExtentBytes\":",
            discovered.cstdlib_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.cstdlib_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.cstdlib_archive_bytes,
            ",\"archiveMembers\":",
            discovered.cstdlib_archive_members,
            '}'));
    }
    if(discovered.process_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-process\":{\"kind\":\"native-freestanding-pinned-process-runtime\",\"available\":true,\"scope\":\"native-pinned-sibling-process-v1\",\"includePath\":",
            quoted(discovered.process_include_dir),
            ",\"archive\":",
            quoted(discovered.process_archive),
            ",\"headerExtentBytes\":",
            discovered.process_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.process_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.process_archive_bytes,
            ",\"archiveMembers\":",
            discovered.process_archive_members,
            '}'));
    }
    if(discovered.memory_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-memory\":{\"kind\":\"native-freestanding-allocation-runtime\",\"available\":true,\"scope\":\"native-selected-allocation-v1\",\"includePath\":",
            quoted(discovered.memory_include_dir),
            ",\"archive\":",
            quoted(discovered.memory_archive),
            ",\"headerExtentBytes\":",
            discovered.memory_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.memory_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.memory_archive_bytes,
            ",\"archiveMembers\":",
            discovered.memory_archive_members,
            '}'));
    }
    if(discovered.stdexcept_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-stdexcept\":{\"kind\":\"native-freestanding-stdexcept-runtime\",\"available\":true,\"scope\":\"native-finite-stdexcept-v1\",\"includePath\":",
            quoted(discovered.stdexcept_include_dir),
            ",\"archive\":",
            quoted(discovered.stdexcept_archive),
            ",\"headerExtentBytes\":",
            discovered.stdexcept_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.stdexcept_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.stdexcept_archive_bytes,
            ",\"archiveMembers\":",
            discovered.stdexcept_archive_members,
            '}'));
    }
    if(discovered.worker_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-worker\":{\"kind\":\"native-freestanding-worker-runtime\",\"available\":true,\"scope\":\"native-joinable-worker-v4\",\"includePath\":",
            quoted(discovered.worker_include_dir),
            ",\"archive\":",
            quoted(discovered.worker_archive),
            ",\"headerExtentBytes\":",
            discovered.worker_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.worker_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.worker_archive_bytes,
            ",\"archiveMembers\":",
            discovered.worker_archive_members,
            '}'));
    }
    if(discovered.system_error_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-system-error\":{\"kind\":\"native-freestanding-system-error-runtime\",\"available\":true,\"scope\":\"native-selected-system-error-v1\",\"includePath\":",
            quoted(discovered.system_error_include_dir),
            ",\"archive\":",
            quoted(discovered.system_error_archive),
            ",\"headerExtentBytes\":",
            discovered.system_error_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.system_error_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.system_error_archive_bytes,
            ",\"archiveMembers\":",
            discovered.system_error_archive_members,
            '}'));
    }

    if(discovered.fs_paths_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-fs-paths\":{\"kind\":\"native-freestanding-fs-paths-runtime\",\"available\":true,\"scope\":\"native-counted-fs-paths-v4\",\"includePath\":",
            quoted(discovered.fs_paths_include_dir),
            ",\"archive\":",
            quoted(discovered.fs_paths_archive),
            ",\"headerExtentBytes\":",
            discovered.fs_paths_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.fs_paths_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.fs_paths_archive_bytes,
            ",\"archiveMembers\":",
            discovered.fs_paths_archive_members,
            '}'));
    }

    if(discovered.platform_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-platform\":{\"kind\":\"native-freestanding-linux-platform-runtime\",\"available\":true,\"scope\":\"native-linux-platform-paths-v13\",\"includePath\":",
            quoted(discovered.platform_include_dir),
            ",\"archive\":",
            quoted(discovered.platform_archive),
            ",\"headerExtentBytes\":",
            discovered.platform_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.platform_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.platform_archive_bytes,
            ",\"archiveMembers\":",
            discovered.platform_archive_members,
            '}'));
    }
    if(discovered.functional_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-functional\":{\"kind\":\"native-freestanding-functional-runtime\",\"available\":true,\"scope\":\"native-owning-functional-v2\",\"includePath\":",
            quoted(discovered.functional_include_dir),
            ",\"archive\":",
            quoted(discovered.functional_archive),
            ",\"headerExtentBytes\":",
            discovered.functional_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.functional_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.functional_archive_bytes,
            ",\"archiveMembers\":",
            discovered.functional_archive_members,
            '}'));
    }
    if(discovered.vector_selected) {
        (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-vector\":{\"kind\":\"native-freestanding-finite-vector-headers\",\"available\":true,\"scope\":\"native-finite-vector-v1\",\"includePath\":",
            quoted(discovered.vector_include_dir),
            ",\"headerExtentBytes\":",
            discovered.vector_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.vector_header_files,
            '}');
    }
    if(discovered.string_selected) {
        (void)byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-string\":{\"kind\":\"native-freestanding-char-string-headers\",\"available\":true,\"scope\":\"native-owned-char-string-v1\",\"includePath\":",
            quoted(discovered.string_include_dir),
            ",\"headerExtentBytes\":",
            discovered.string_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.string_header_files,
            '}');
    }
    if(discovered.output_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestanding-output\":{\"kind\":\"native-freestanding-output-runtime\",\"available\":true,\"scope\":\"native-explicit-file-output-v1\",\"includePath\":",
            quoted(discovered.output_include_dir),
            ",\"archive\":",
            quoted(discovered.output_archive),
            ",\"headerExtentBytes\":",
            discovered.output_header_extent_bytes,
            ",\"headerFiles\":",
            discovered.output_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.output_archive_bytes,
            ",\"archiveMembers\":",
            discovered.output_archive_members,
            '}'));
    }
    if(discovered.network_selected) {
        (void)(byte_output::write_report(byte_output::stdout_sink(),
            ",\"network\":{\"kind\":\"native-loopback-runtime\",\"available\":true,\"header\":",
            quoted(discovered.network_header),
            ",\"includePath\":",
            quoted(discovered.network_include_dir),
            ",\"archive\":",
            quoted(discovered.network_archive),
            ",\"headerExtentBytes\":",
            discovered.network_header_extent_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"archiveBytes\":",
            discovered.network_archive_bytes,
            ",\"archiveMembers\":",
            discovered.network_archive_members,
            '}'));
    }
    (void)(byte_output::write_report(byte_output::stdout_sink(),
            "},"
                 "\"capabilities\":{\"nativeCompile\":true,\"sdkAssemblyScope\":\"native-sdk-components-v1\",\"corePackagingScope\":\"native-core-package-v1\",\"systemFoundationScope\":\"native-system-foundation-v1\",\"networkFoundationScope\":\"native-loopback-foundation-v1\",\"freestandingErrnoScope\":\"native-freestanding-errno-v1\",\"freestandingRuntimeScope\":\"native-freestanding-runtime-v1\",\"freestandingCstdlibScope\":\"native-freestanding-cstdlib-v1\",\"freestandingOutputScope\":\"native-freestanding-output-v1\",\"freestandingStringScope\":\"native-owned-char-string-v1\",\"freestandingFunctionalScope\":\"native-owning-functional-v2\",\"freestandingVectorScope\":\"native-finite-vector-v1\",\"freestandingPlatformScope\":\"native-linux-platform-paths-v13\",\"freestandingProcessScope\":\"native-pinned-sibling-process-v1\",\"freestandingMemoryScope\":\"native-selected-allocation-v1\",\"freestandingStdexceptScope\":\"native-finite-stdexcept-v1\",\"freestandingWorkerScope\":\"native-joinable-worker-v4\",\"freestandingSystemErrorScope\":\"native-selected-system-error-v1\",\"freestandingFsPathsScope\":\"native-counted-fs-paths-v4\",\"cpp2FrontendScope\":\"native-cpp2-scalar-v1\",\"strictScope\":\"native-runtime-scope-v1\","
                 "\"linkProofScope\":\"native-link-scope-v1\",\"moduleProviderScope\":\"native-module-provider-v1\",\"moduleImporterScope\":\"native-module-importer-v1\",\"moduleBatchScope\":\"native-module-batch-v1\",\"ordinaryModuleScope\":\"native-ordinary-module-v1\",\"strictModuleProgramScope\":\"native-strict-module-program-v1\",\"strictModuleChainScope\":\"native-strict-module-chain-v1\",\"strictModuleGroupsScope\":\"native-strict-module-source-groups-v1\",\"tuDependencyScope\":\"native-tu-dependencies-v1\",\"typedFactsScope\":\"native-typed-facts-v1\",\"impactFactsScope\":\"ordinary-tu-v1\",\"diagnosticFactsScope\":\"native-production-diagnostics-v1\",\"ownershipSummaryScope\":\"native-interprocedural-ownership-v1\",\"nativeRuntimeObligationScope\":\"native-selected-runtime-obligations-v1\",\"strictRuleScope\":\"native-language-rules-v1\",\"coreUnionScope\":\"native-core-active-union-v1\",\"coreArrayScope\":\"native-core-fixed-array-v1\",\"coreByteScope\":\"native-core-byte-array-v1\",\"coreTlsScope\":\"native-private-scalar-tls-v1\",\"coreWideScalarScope\":\"native-lp64-unsigned-distance-v1\",\"coreWideNarrowingScope\":\"native-lp64-guarded-u32-v1\",\"coreMutableBoolScope\":\"native-same-tu-mutable-bool-v1\",\"coreArrayViewScope\":\"native-same-tu-readonly-byte-view-v1\",\"coreWideAdditionScope\":\"native-lp64-ptrdiff-guarded-addition-v1\",\"coreSignedDescriptorScope\":\"native-lp64-guarded-descriptor-result-v1\",\"coreInputRangeScope\":\"native-lp64-guarded-input-range-v1\",\"coreEnumScope\":\"native-same-tu-u8-enum-v1\",\"coreTypeOnlyTemplateScope\":\"native-type-identity-patterns-v1\",\"coreInertByteRecordScope\":\"native-inert-byte-record-layout-v1\",\"coreInertOpaqueScope\":\"native-inert-opaque-record-identity-v1\",\"coreStaticScalarMemberScope\":\"native-static-scalar-member-v1\",\"runtimeModel\":\"course-initial-thread\",\"staticTls\":true},"
                 "\"work\":{\"manifestBytes\":",
            discovered.manifest_bytes,
            ",\"pathProbes\":",
            discovered.path_probes,
            ",\"driverBytes\":",
            discovered.driver_bytes,
            ",\"headerFiles\":",
            discovered.header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"headerBytes\":",
            discovered.header_bytes,
            ",\"archiveBytes\":",
            discovered.archive_bytes,
            ",\"archiveMembers\":",
            discovered.archive_members,
            ",\"moduleBmiBytes\":",
            discovered.module_bmi_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"moduleObjectBytes\":",
            discovered.module_object_bytes,
            ",\"moduleRecords\":",
            discovered.module_records,
            ",\"coreHeaderFiles\":",
            discovered.core_header_files,
            ",\"coreHeaderBytes\":",
            discovered.core_header_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"coreModuleBmiBytes\":",
            discovered.core_module_bmi_bytes,
            ",\"coreModuleObjectBytes\":",
            discovered.core_module_object_bytes,
            ",\"coreModuleRecords\":",
            discovered.core_module_records,
            ",\"systemHeaderFiles\":",
            discovered.system_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"systemHeaderBytes\":",
            discovered.system_header_bytes,
            ",\"systemArchiveBytes\":",
            discovered.system_archive_bytes,
            ",\"systemArchiveMembers\":",
            discovered.system_archive_members,
            ",\"networkHeaderFiles\":",
            discovered.network_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"networkHeaderBytes\":",
            discovered.network_header_bytes,
            ",\"networkArchiveBytes\":",
            discovered.network_archive_bytes,
            ",\"networkArchiveMembers\":",
            discovered.network_archive_members,
            ",\"errnoHeaderFiles\":",
            discovered.errno_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"errnoHeaderBytes\":",
            discovered.errno_header_bytes,
            ",\"errnoArchiveBytes\":",
            discovered.errno_archive_bytes,
            ",\"errnoArchiveMembers\":",
            discovered.errno_archive_members,
            ",\"stdioHeaderFiles\":",
            discovered.stdio_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"stdioHeaderBytes\":",
            discovered.stdio_header_bytes,
            ",\"stdioArchiveBytes\":",
            discovered.stdio_archive_bytes,
            ",\"stdioArchiveMembers\":",
            discovered.stdio_archive_members,
            ",\"freestandingHeaderFiles\":",
            discovered.freestanding_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"freestandingHeaderBytes\":",
            discovered.freestanding_header_bytes,
            ",\"cstdlibHeaderFiles\":",
            discovered.cstdlib_header_files,
            ",\"cstdlibHeaderBytes\":",
            discovered.cstdlib_header_bytes,
            ",\"cstdlibArchiveBytes\":",
            discovered.cstdlib_archive_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"cstdlibArchiveMembers\":",
            discovered.cstdlib_archive_members,
            ",\"processHeaderFiles\":",
            discovered.process_header_files,
            ",\"processHeaderBytes\":",
            discovered.process_header_bytes,
            ",\"processArchiveBytes\":",
            discovered.process_archive_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"processArchiveMembers\":",
            discovered.process_archive_members,
            ",\"memoryHeaderFiles\":",
            discovered.memory_header_files,
            ",\"memoryHeaderBytes\":",
            discovered.memory_header_bytes,
            ",\"memoryArchiveBytes\":",
            discovered.memory_archive_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"memoryArchiveMembers\":",
            discovered.memory_archive_members,
            ",\"stdexceptHeaderFiles\":",
            discovered.stdexcept_header_files,
            ",\"stdexceptHeaderBytes\":",
            discovered.stdexcept_header_bytes,
            ",\"stdexceptArchiveBytes\":",
            discovered.stdexcept_archive_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"stdexceptArchiveMembers\":",
            discovered.stdexcept_archive_members,
            ",\"workerHeaderFiles\":",
            discovered.worker_header_files,
            ",\"workerHeaderBytes\":",
            discovered.worker_header_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"workerArchiveBytes\":",
            discovered.worker_archive_bytes,
            ",\"workerArchiveMembers\":",
            discovered.worker_archive_members,
            ",\"systemErrorHeaderFiles\":",
            discovered.system_error_header_files,
            ",\"systemErrorHeaderBytes\":",
            discovered.system_error_header_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"systemErrorArchiveBytes\":",
            discovered.system_error_archive_bytes,
            ",\"systemErrorArchiveMembers\":",
            discovered.system_error_archive_members,
            ",\"fsPathsHeaderFiles\":",
            discovered.fs_paths_header_files,
            ",\"fsPathsHeaderBytes\":",
            discovered.fs_paths_header_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"fsPathsArchiveBytes\":",
            discovered.fs_paths_archive_bytes,
            ",\"fsPathsArchiveMembers\":",
            discovered.fs_paths_archive_members,
            ",\"platformHeaderFiles\":",
            discovered.platform_header_files,
            ",\"platformHeaderBytes\":",
            discovered.platform_header_bytes,
            ",\"platformArchiveBytes\":",
            discovered.platform_archive_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"platformArchiveMembers\":",
            discovered.platform_archive_members,
            ",\"functionalHeaderFiles\":",
            discovered.functional_header_files,
            ",\"functionalHeaderBytes\":",
            discovered.functional_header_bytes,
            ",\"functionalArchiveBytes\":",
            discovered.functional_archive_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"functionalArchiveMembers\":",
            discovered.functional_archive_members,
            ",\"vectorHeaderFiles\":",
            discovered.vector_header_files,
            ",\"vectorHeaderBytes\":",
            discovered.vector_header_bytes,
            ",\"stringHeaderFiles\":",
            discovered.string_header_files) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"stringHeaderBytes\":",
            discovered.string_header_bytes,
            ",\"outputHeaderFiles\":",
            discovered.output_header_files,
            ",\"outputHeaderBytes\":",
            discovered.output_header_bytes,
            ",\"outputArchiveBytes\":",
            discovered.output_archive_bytes) &&
        byte_output::write_report(byte_output::stdout_sink(),
            ",\"outputArchiveMembers\":",
            discovered.output_archive_members,
            "}}\n"));
    return byte_output::good(byte_output::stdout_sink()) ? 0 : 1;
#else
    return fail("native SDK discovery requires a Linux x86-64 native CXC build");
#endif
}

int module_inspect(const Strings& args)
{
    auto fail=[](const std::string& e){cxc::driver_error(e);return 2;};
#if defined(__linux__) && defined(__x86_64__) && !defined(CXC_CROSS_MINGW)
    if(args.size()!=6||args[2]!="inspect"||args[3]!="--bmi"||args[4].empty()||
       args[4]=="-"||args[5]!="--json")
        return fail("usage: cxc module inspect --bmi PATH --json");
    driver::NativeModuleBmi b;driver::NativeModuleBmiWork w;std::string error;
    if(!driver::read_native_module_bmi(args[4],b,w,error))return fail(error);
    return driver::write_native_module_bmi_json(byte_output::stdout_sink(),b,w)&&
           byte_output::good(byte_output::stdout_sink())?0:1;
#else
    (void)args;return fail("native module BMI inspection requires Linux x86-64 CXC");
#endif
}

int run(const Strings& raw,const char* const* environment=nullptr)
{
    if(raw.size()>1 && raw[1]=="sdk") return sdk_inspect(raw);
    if(raw.size()>1 && raw[1]=="module") return module_inspect(raw);
	// Only a literal first token introduces a command. Normalize it to the
	// shared driver planner before any capture or backend dispatch.
	Strings args(raw);
	if (args.size() >= 3 && args[1] == "help" && args[2] == "emit")
	{
		args[1] = "emit";
		args[2] = "--help";
	}
	if (args.size() >= 3 && args[1] == "help" && args[2] == "interpret")
	{
		args[1] = "interpret";
		args[2] = "--help";
	}
	const bool canonical_emit = args.size() > 1 && args[1] == "emit";
	const bool canonical_interpret = args.size() > 1 && args[1] == "interpret";
	if (canonical_interpret) args[1] = "--interpret";
	std::string route_error;
	if (canonical_emit)
	{
		if (args.size() == 2)
			route_error = "emit requires an output kind";
		else if (args[2] == "--help" || args[2] == "-h")
			args.erase(args.begin() + 1);
		else if (args[2] == "ast" || args[2] == "types" || args[2] == "semantics" ||
			args[2] == "editor-facts" || args[2] == "lowir")
		{
			const bool native_lowir = args[2] == "lowir";
			args[1] = "--emit-" + args[2];
			args.erase(args.begin() + 2);
			if (native_lowir)
				args.insert(args.begin() + 2, "--cxc-native-lowir-view");
		}
		else
		{
			route_error = "unknown emit kind '" + args[2] + "'";
			args.erase(args.begin() + 1, args.begin() + 3);
		}
	}
	if (!canonical_emit && args.size() > 1 && args[1] == "plan")
		args[1] = "--print-plan";

	if (!canonical_emit && args.size() > 1 && args[1] == "repl")
	{
		Strings invocation(1, interpretation::component(program_path(args[0]), "cxc-repl"));
		invocation.insert(invocation.end(), args.begin() + 2, args.end());
		return interpretation::run_component(invocation);
	}
	Request request;
	parse(request, args, canonical_interpret);
	if (canonical_emit && (request.primary_emits > 1 || request.primary_stage_flag || request.interpret))
		route_error = "emit selects one primary output; incompatible compilation or interpretation mode";
	if (!route_error.empty())
	{
		request.error = route_error;
		// A conflicting interpretation action must not bypass normal option
		// diagnostics or choose the interpreter's result protocol.
		request.interpret = false;
	}
	const std::string self = program_path(args[0]);
	const std::string selected = driver::choose_engine_path(self,request.engine);
	Strings cmd = command(selected, request);
	if (request.interpret)
	{
		if (request.help && request.error.empty()) { (void)byte_output::write_report(byte_output::stdout_sink(),
            (canonical_interpret ? kInterpretUsage : kUsage)); return 0; }
#ifndef CXC_CROSS_MINGW
		return interpretation::execute(request, cmd, self, cxc_native_main,environment);
#else
		return interpretation::failure("native interpretation is unavailable in this cross driver", request.json);
#endif
	}
	if (request.json && !request.plan && !request.help && !request.version)
	{
		std::unique_ptr<Compilation> result(new Compilation(request, self));
		if (!result->prepare(args))
			return result->report();
#ifdef _WIN32
		result->execute(args, program_path(""));
		return result->report();
#elif defined(__GLIBC__)
		if (!result->arm(cmd))
			return result->report();
		// There is exactly one reporting path from here, the on_exit hook.
		result.release();
		request.json = false;
#else
		result->error = "compilation JSON requires GNU/Linux or Windows";
		return result->report();
#endif
	}
	if (!request.error.empty())
	{
		if (request.json)
			(void)byte_output::write_report(byte_output::stdout_sink(),
            "{\"schema\":\"cxc.error.v1\",\"error\":",
            quoted(request.error),
            "}\n");
		else
			(void)byte_output::write_report(byte_output::stderr_sink(),
            "cxc: ",
            request.error,
            '\n');
		return 2;
	}
	if (request.json)
		describe(request, cmd, self);
	else if (request.plan)
	{
		for (const std::string& arg : cmd)
			(void)byte_output::write_report(byte_output::stdout_sink(),
            quoted(arg),
            '\n');
	}
	else if (request.version)
		(void)byte_output::write_report(byte_output::stdout_sink(),
            "CXC ",
            kVersion,
            " (",
            (request.engine == "native" ? "CXCfronted" : "GNU C++ frontend"),
            ", ",
            request.engine,
            ")\n");
	else if (request.help || args.size() == 1)
		(void)byte_output::write_report(byte_output::stdout_sink(),
            (canonical_emit ? kEmitUsage : kUsage));
	else
	{
		// Both compiler entry points can reorder arguments in place.
		Strings storage(cmd);
		std::vector<char*> argv;
		for (std::string& arg : storage)
			argv.push_back(&arg[0]);
		argv.push_back(nullptr);
#ifdef CXC_LINK_GNU
		if (request.engine == "gcc")
		{
#ifdef _WIN32
			if (!install_driver_path(selected))
			{
				std::cerr << "cxc: unable to prepare the SDK binary search path\n";
				return 2;
			}
#endif
			return cxc_gnu_main(static_cast<int>(cmd.size()), argv.data());
		}
#endif
#ifndef CXC_CROSS_MINGW
		return cxc_native_main(static_cast<int>(cmd.size()), argv.data());
#else
		return 2;
#endif
	}
	return 0;
}
} // namespace
} // namespace cxc

#ifdef _WIN32
int wmain(int argc, wchar_t** argv)
{
	cxc::Strings args;
	for (int i = 0; i < argc; ++i)
		args.push_back(cxc::narrow(argv[i]));
	return cxc::run(args);
}
#elif __STDC_HOSTED__
int main(int argc, char** argv)
{
	return cxc::run(cxc::Strings(argv, argv + argc));
}
#else
// The actual Native internal _start supplies argc, argv and envp; the
// scoped process provider borrows that precise inherited environment.
int main(int argc,char** argv,char** envp)
{
	return cxc::run(cxc::Strings(argv,argv+argc),envp);
}
#endif
