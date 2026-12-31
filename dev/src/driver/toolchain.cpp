#include "driver/toolchain.h"
#include "preprocess/source/tu_dependency_facts.h"
#include "driver/interpret_module_report.h"
#include "driver/native_strict_report.h"
#include "driver/native_strict_constant_object.h"
#include "driver/native_module_bmi.h"
#include "driver/ordinary_module.h"
#include "driver/native_module_bmi_json.h"
#include "driver/native_module_import.h"
#include "driver/native_diagnostic_facts.h"
#include "sema/native_typed_facts.h"
#include "native/object/native_runtime_obligation_record.h"
#include "sema/native_module_provider.h"
#include "driver/native_module_batch.h"
#include "driver/native_module_batch_registry.h"
#include "driver/native_strict_module_program.h"
#include "driver/native_link_transaction.h"
#include "driver/native_dump_output.h"
#include "driver/native_sdk_discovery.h"
#include "driver/native_cpp2.h"
#include <filesystem>
#include "sema/native_strict_scope.h"
#include "sema/native_strict_grouped_expected_declarations.h"
#include "sema/native_expected_source_observer.h"
#include "sema/native_expected_layout_observer.h"
#include "sema/native_strict_summary.h"
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "gpu_compile/native_strict_unexpected_local_lowir.hpp"
#include "gpu_compile/native_strict_expected_provider_data.hpp"
#include "gpu_compile/native_strict_expected_provider_returns.hpp"
#include "gpu_compile/native_strict_expected_provider_lifetime.hpp"
#include "gpu_compile/native_program_scope_evaluation.hpp"
#include "gpu_compile/native_program_source_bridge.hpp"
#include "native/object/native_strict_unexpected_machine.hpp"
#include "native/object/native_strict_expected_provider_machine.hpp"
#include "native/object/native_strict_expected_provider_layout.hpp"
#include "native/object/native_program_layout_elf.hpp"
#include "native/object/native_program_entry_abi.hpp"
#include "native/object/native_program_candidate_machine.hpp"
#include "driver/native_grouped_expected_admission.hpp"
#include "native/object/native_strict_parser_abi.h"
#include "native/object/native_strict_parser_forward.h"
#include "native/object/native_program_target_abi.hpp"
#include "native/object/native_program_caller_machine.hpp"
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "gpu_compile/native_strict_pair_lowir.hpp"
#include "gpu_compile/native_strict_integral_lowir.hpp"
#include "gpu_compile/native_strict_byte_lowir.hpp"
#include "gpu_compile/native_strict_parser_lowir.hpp"
#include "gpu_compile/native_strict_parser_forward_lowir.hpp"

#include <algorithm>
#include <array>
#include "support/phase_clock.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#if __STDC_HOSTED__
#include <sys/stat.h>
#if defined(__linux__) || defined(__APPLE__)
#include <unistd.h>
#include <sys/wait.h>
#include <cerrno>
#endif
#else
#include <cx/native_platform_linux.hpp>
#include <cx/native_linux_io.hpp>
#endif
#include "support/path_identity.h"
#include "support/file_bytes.h"
#include <utility>
#include <unordered_set>
#include <unordered_map>
#include <tuple>
#include <cstring>
#include "sema/conversions.h"
#include <vector>

#include "abi/itanium/abi_encoding_error.h"
#include "driver/host_environment.h"
#include "driver/host_link.h"
#include "driver/make_dependencies.h"
#include "driver/native_assembly.h"
#include "driver/native_lowered_impact.hpp"
#include "driver/aarch64_environment.h"
#include "aarch64/backend.h"
#include "aarch64/link.h"
#include "driver/wasm_environment.h"
#include "driver/wasm_link_options.h"
#include "lex/post_token_writer.h"
#include "lex/post_tokenizer.h"
#include "lower/program_lowering.h"
#include "lowir/text_reader.h"
#include "lowir/text_writer.h"
#include "lowir/validator.h"
#include "gpu_compile/native_compile_facts.hpp"
#include "gpu_compile/lowir_facts.hpp"
#include "native/link/link_facts_json.h"
#include "native/backend_error.h"
#include "native/link/linker.h"
#include "native/link/inputs.h"
#include "native/link/runtime_library.h"
#include "native/object/elf_object.h"
#include "native/object/macho_object.h"
#include "native/object/object_compiler.h"
#include "opt/optimizer.h"
#include "sema/analyzer.h"
#include "support/internal_error.h"
#include "support/telemetry.h"
#include "support/tool_errors.h"
#include "support/version.h"
#include "syntax/syntax_unit.h"
#include "driver/named_module_rule.h"
#include <sstream>
#include "wasm/backend.h"
#include "wasm/assembly.h"

#if CPPGM_TELEMETRY_ENABLED
#include "support/peak_rss.h"
#endif

namespace driver {

namespace {

// An input in command-line order: a source, serialized LowIR (`.lowir`,
// PA33), an object, or a -l library.
struct Input
{
	enum class Kind
	{
		Source,
		Assembly,
		LowIR,
		Object,
		Library
	};

	Kind kind;
	std::string name;
	bool inferred_c;
	bool course_object;
    bool sdk_runtime=false;
    bool sdk_system=false;
    bool sdk_network=false;
    bool sdk_errno=false;
    bool sdk_stdio=false;
    bool sdk_cstdlib=false;
    bool sdk_output=false;
    bool sdk_functional=false;
    bool sdk_platform=false;
    bool sdk_process=false;
    bool sdk_memory=false;
    bool sdk_stdexcept=false;
    bool sdk_worker=false;
    bool sdk_system_error=false;
    bool sdk_fs_paths=false;
};

struct OrdinaryRecheckSession {
    OrdinaryModuleRecheck proof;
    native::object::ObjectFile object;
};
struct PreparedHeaderUnit;
// Only two fresh actions in the same transaction can share this export.
// No serialized receipt, user symbol or object file can construct it.
struct StrictParserExport {
    sema::NativeParserInterface interface;
    native::NativeStrictParserEntry entry;
};

struct Invocation
{
	std::string source_language;
	std::string standard;
	SourceExceptions exceptions = SourceExceptions::Default;
	CEnvironment c_environment = CEnvironment::TargetDefault;
	native::Target target = native::host_target();
	bool compile_only = false;
	// -S -emit-lowir: each input's program as -c compiles it, after the
	// LowIR optimizer, written as LowIR text instead of an object (clang's
	// -S -emit-llvm).
	bool emit_lowir = false;
	std::string compile_facts_output;
    std::string program_facts_output;
	bool native_strict = false;
    bool strict_program=false;
    std::string strict_provider,strict_provider_dir;
    StrictParserExport* parser_export=nullptr;
    const StrictParserExport* parser_import=nullptr;
    bool provisional_runtime=false;
    sema::NativeAllocationRoleSource provisional_role;
    std::string strict_module_manifest;
    NativeStrictModuleProgram* module_program=nullptr;
    std::string ownership_facts;
    sema::NativeStrictSummarySet* ownership=nullptr;
	std::string safety_report_output;
    std::string module_provider,module_bmi,module_facts;
    bool ordinary_module=false;
    std::string module_query_facts;
    std::string recheck_private,recheck_facts;
    OrdinaryRecheckSession* recheck=nullptr;
    OrdinaryModuleAction* ordinary_action=nullptr;
    std::string module_batch,module_batch_facts,module_original_bmi;
    NativeModuleBatchRegistry* batch_registry=nullptr;
    NativeModuleBatchUnit* batch_unit=nullptr;
    std::string dependency_facts_output,cpp2_facts_output;
    std::string include_trace_output,analysis_facts_output;
    bool analysis_completion=false;
    NativeCpp2Translation* cpp2_result=nullptr;
    bool cpp2_user_preprocessing=false;
    NativeTuDependencyFacts* dependency_facts_result=nullptr;
    NativeModuleBmi* module_result=nullptr;
    std::vector<NativeModuleImportMapping> module_imports;
    std::string module_import_facts;
    NativeModuleImportPlan* module_import_result=nullptr;
    std::string typed_facts_output,diagnostic_facts_output;
    bool impact_only=false;
    sema::NativeTypedFactsReport* typed_facts_result=nullptr;
    NativeDiagnosticReport* diagnostic_result=nullptr;
    std::vector<std::string> report_original_outputs;
    std::string report_original_object;
    bool* report_alias_invalid=nullptr;
    bool* report_strict_rejected=nullptr;
	std::string link_facts_output;
    native::link::SharedInputs shared_inputs;
	// -fno-lowir-passes: the program goes to the back end (or to the text)
	// without the LowIR optimizer; the back end still runs at the -O level.
	// A program -S -emit-lowir wrote compiles so to the object -c gives.
	bool lowir_passes = true;
	bool position_independent = false;
	bool red_zone = true;
	native::X86CodeOptions x86_code;
	bool x86_code_explicit = false;
	bool asynchronous_unwind_tables = true;
	bool unwind_tables = false;
	bool disable_sse2 = false;
	bool disable_mmx = false;
	FloatContract float_contract = FloatContract::Off;
	bool fixed_x18 = false;
	bool general_regs_only = false;
	// -ffunction-sections: each function in a section of its own.
	bool function_sections = false;
	bool preprocess_only = false;
	bool preprocess_text = false;
	std::string module_format, module_file, module_target;
	bool dump_macros = false;
	bool trace_includes = false;
	bool assembler_version = false;
	MakeDependencies dependencies;
	ir_model::SymbolVisibility visibility = ir_model::SV_DEFAULT;
	bool visibility_inlines_hidden = false;
	// -fsyntax-only: each source analyzed, nothing lowered or written.
	bool syntax_only = false;
	uint64_t constexpr_step_limit = sema::Analyzer::default_constexpr_step_limit;
	bool ignore_narrowing = false;
	bool debug_info = false;
	bool debug_types = false;
	bool debug_optimization = false;
	bool stats = false;
    bool header_stats=false;
    std::string header_batch;
    std::string batch_object;
    std::string batch_delta;
    PreparedHeaderUnit* prepared_header=nullptr;
    cxc::support::HeaderPhases* header_phases=nullptr;
	bool strict_aliasing = true;
	bool zero_automatic_variables = false;
	// --stats-functions: the object back end's per-function census
	// (native/object/function_census.h), after each unit's compilation.
	bool function_census = false;
	// -O<n>: the LowIR optimization level before object
	// generation; omitted, -O0.
	opt::OptimizerOptions optimizer;
	std::string output;
	std::string sysroot;
    NativeSdkDiscovery native_sdk;
    bool sdk_core_headers=false,sdk_system=false,sdk_network=false,sdk_errno=false,sdk_stdio=false,sdk_freestanding_headers=false,sdk_cstdlib=false,sdk_output=false,sdk_functional=false,sdk_platform=false,sdk_process=false,sdk_memory=false,sdk_stdexcept=false,sdk_worker=false,sdk_system_error=false,sdk_fs_paths=false;
	std::string resource_directory;
	bool no_standard_libraries = false;
	bool no_startfiles = false;
	bool pthread = false;
	HostLinkOptions host_link;
	uint32_t wasm_stack_size = 0;
	bool wasm_atomics = true;
	bool wasm_atomics_explicit = false;
	backend::WasmLinkOptions wasm_link;
	bool whole_source_lto = false;
	std::vector<Input> inputs;
	std::vector<std::string> library_paths;
	std::vector<std::string> exports;
	PreprocessorOptions preprocessor;
	std::unique_ptr<PreprocessorOptions> c_preprocessor;

	const PreprocessorOptions& source_preprocessor(const Input& input) const
	{
		return c_preprocessor && input.inferred_c ? *c_preprocessor : preprocessor;
	}
};

bool machine_code_option(const std::string& option, Invocation& invocation)
{
	if (option != "-mgeneral-regs-only")
		return float_contract_option(option, invocation.float_contract) ||
			fixed_x18_option(option, &invocation.fixed_x18);
	invocation.general_regs_only = true;
	invocation.optimizer.vectorize = false;
	return true;
}

bool starts_with(const std::string& value, const char* prefix)
{
	return value.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
}

bool ends_with(const std::string& value, const char* suffix)
{
	const size_t length = std::char_traits<char>::length(suffix);
	return value.size() >= length && value.compare(value.size() - length, length, suffix) == 0;
}

bool object_name(const std::string& name)
{
	return ends_with(name, ".o") || ends_with(name, ".obj") || ends_with(name, ".a") || ends_with(name, ".so") ||
		ends_with(name, ".dylib");
}

// -O<level> as GCC reads it: -O is -O1, -Os, -Oz and -Og keep their nearest
// level, -Ofast and -O4 and beyond are -O3. Returns -1 for no -O option.
int optimization_level(const std::string& arg)
{
	if (!starts_with(arg, "-O"))
		return -1;
	const std::string level = arg.substr(2);
	if (level.empty() || level == "g")
		return 1;
	if (level == "s" || level == "z")
		return 2;
	if (level == "fast")
		return 3;
	for (char c : level)
		if (c < '0' || c > '9')
			throw InvocationError("unsupported option: " + arg);
	const unsigned long n = std::strtoul(level.c_str(), nullptr, 10);
	return n > 3 ? 3 : static_cast<int>(n);
}

uint64_t constexpr_step_limit(const std::string& option)
{
	const size_t first = option.find('=') + 1;
	const uint64_t max = std::numeric_limits<uint64_t>::max();
	uint64_t value = 0;
	if (first == option.size())
		throw InvocationError("missing operation limit in " + option);
	for (size_t i = first; i < option.size(); ++i)
	{
		const unsigned digit = static_cast<unsigned>(option[i] - '0');
		if (digit > 9 || value > (max - digit) / 10)
			throw InvocationError("invalid operation limit in " + option);
		value = value * 10 + digit;
	}
	return value;
}

// The value of an option given as `-X value` or `-Xvalue`; false when
// args[i] is not the option.
bool option_value(const std::vector<std::string>& args, size_t& i, const char* option, std::string& value)
{
	const std::string& arg = args[i];
	if (arg == option)
	{
		if (i + 1 >= args.size())
			throw InvocationError(std::string("missing argument after ") + option);
		value = args[++i];
		return true;
	}
	if (starts_with(arg, option) && arg.size() > std::char_traits<char>::length(option))
	{
		value = arg.substr(std::char_traits<char>::length(option));
		return true;
	}
	return false;
}

bool parse_include_option(const std::vector<std::string>& args, size_t& i, PreprocessorOptions& options)
{
	std::string value;
	if (option_value(args, i, "-iquote", value))
		options.quote_include_paths.push_back(std::move(value));
	else if (option_value(args, i, "-isystem", value))
		options.system_include_paths.push_back(std::move(value));
	else if (option_value(args, i, "-I", value))
		options.include_paths.push_back(std::move(value));
	else if (embed_directory_option(args[i], &options.embed_paths))
		return true;
	else
		return false;
	return true;
}

bool x86_float_option(const std::string& arg, Invocation& invocation)
{
	PreprocessorOptions& preprocessor = invocation.preprocessor;
	if (arg == "-mno-sse")
	{
		preprocessor.sse = preprocessor.sse2 = false;
		preprocessor.sse_level = 0;
	}
	else if (arg == "-mno-sse2")
	{
		invocation.disable_sse2 = true;
		preprocessor.sse2 = false;
		preprocessor.sse_level = 0;
	}
	else if (arg == "-msse")
	{
		preprocessor.sse = true;
		preprocessor.sse2 = !invocation.disable_sse2;
	}
	else if (arg == "-msse2")
	{
		invocation.disable_sse2 = false;
		preprocessor.sse = preprocessor.sse2 = true;
	}
	else if (arg == "-mno-80387" || arg == "-mno-x87" || arg == "-m80387" || arg == "-mx87" || arg == "-mhard-float")
		invocation.x86_code.x87 = arg == "-m80387" || arg == "-mx87" || arg == "-mhard-float";
	else if (arg == "-mno-fp-ret-in-387" || arg == "-mfp-ret-in-387")
		invocation.x86_code.x87_return = arg == "-mfp-ret-in-387";
	else if (arg == "-mno-mmx" || arg == "-mmmx")
		invocation.disable_mmx = arg == "-mno-mmx";
	else if (sse_option(arg, preprocessor.sse_level))
	{
		if (preprocessor.sse_level != 0)
		{
			invocation.disable_sse2 = false;
			preprocessor.sse = preprocessor.sse2 = true;
		}
	}
	else
		return false;
	invocation.x86_code_explicit = true;
	return true;
}

bool x86_code_option(const std::string& arg, Invocation& invocation)
{
	if (arg == "-mred-zone" || arg == "-mno-red-zone")
		invocation.red_zone = arg == "-mred-zone";
	else if (arg == "-fasynchronous-unwind-tables" || arg == "-fno-asynchronous-unwind-tables")
		invocation.asynchronous_unwind_tables = arg == "-fasynchronous-unwind-tables";
	else if (arg == "-funwind-tables" || arg == "-fno-unwind-tables")
		invocation.unwind_tables = arg == "-funwind-tables";
	else if (arg == "-fjump-tables" || arg == "-fno-jump-tables")
		invocation.x86_code.jump_tables = arg == "-fjump-tables";
	else if (starts_with(arg, "-mregparm="))
	{
		if (arg.size() != 11 || arg.back() < '0' || arg.back() > '3')
			throw InvocationError("-mregparm requires a count between 0 and 3");
		invocation.x86_code.regparm = static_cast<uint8_t>(arg.back() - '0');
	}
	else if (starts_with(arg, "-mpreferred-stack-boundary="))
	{
		if (arg.size() != 28 || arg.back() < '2' || arg.back() > '4')
			return true; // larger alignments do not change the legacy code mode
		invocation.x86_code.stack_alignment = static_cast<uint8_t>(1 << (arg.back() - '0'));
	}
	else if (arg == "-mcmodel=kernel" || arg == "-mcmodel=small")
	{
		invocation.x86_code_explicit = true;
		invocation.x86_code.kernel_model = arg == "-mcmodel=kernel";
	}
	else if (arg == "-mindirect-branch=keep" || arg == "-mindirect-branch=thunk-extern" ||
		arg == "-mindirect-branch=thunk-inline")
	{
		invocation.x86_code_explicit = true;
		invocation.x86_code.indirect_branch = arg == "-mindirect-branch=thunk-extern"
			? native::IndirectBranch::ExternalThunk
			: arg == "-mindirect-branch=thunk-inline" ? native::IndirectBranch::InlineThunk
													  : native::IndirectBranch::Keep;
	}
	else if (arg == "-mindirect-branch-register" || arg == "-mno-indirect-branch-register")
	{
		invocation.x86_code_explicit = true;
		invocation.x86_code.indirect_register_only = arg == "-mindirect-branch-register";
	}
	else if (arg == "-mindirect-branch-cs-prefix" || arg == "-mno-indirect-branch-cs-prefix")
	{
		invocation.x86_code_explicit = true;
		invocation.x86_code.indirect_thunk_cs_prefix = arg == "-mindirect-branch-cs-prefix";
	}
	else
		return x86_float_option(arg, invocation);
	return true;
}

void configure_x86_code_options(Invocation& invocation)
{
	if (!invocation.x86_code_explicit)
		return;
	if (target_model::describe(invocation.target).architecture != target_model::Architecture::X86_64 &&
		!target_model::is_i386(invocation.target))
		throw InvocationError("x86 machine options require an x86 target");
	if (invocation.x86_code.indirect_branch == native::IndirectBranch::ExternalThunk &&
		invocation.target != native::Target::Linux)
		throw InvocationError("external x86 indirect-branch thunks require an ELF target");
	if (invocation.x86_code.kernel_model &&
		(invocation.target != native::Target::Linux || invocation.position_independent))
		throw InvocationError("the x86 kernel code model requires non-PIC ELF output");
	PreprocessorOptions& preprocessor = invocation.preprocessor;
	invocation.x86_code.sse2 = preprocessor.sse2;
	invocation.optimizer.vectorize = preprocessor.sse2;
	std::string macros;
	if (invocation.x86_code.kernel_model)
		macros += "#define __code_model_kernel__ 1\n";
	if (!invocation.x86_code.x87)
		macros += "#define _SOFT_FLOAT 1\n";
	if (!preprocessor.sse2)
		macros += "#undef __SSE2_MATH__\n";
	if (!preprocessor.sse)
		macros += "#undef __SSE_MATH__\n";
	if (invocation.disable_mmx)
		macros += "#undef __MMX__\n";
	preprocessor.command_line.insert(0, macros);
}

// GCC flags that change the program's types, layout, ABI or observable
// behavior, which this compiler does not honor: refused rather than
// accepted with another meaning (README: build-system flags are honored or
// harmless).
bool refused_flag(const std::string& arg)
{
	static const char* const kRefused[] = { "-fshort-enums", "-fpack-struct", "-funsigned-bitfields",
		"-fno-signed-bitfields", "-fno-elide-constructors", "-mx32", "-mlong-double-64", "-mlong-double-128",
		"-msoft-float", "-mfpmath=387", "-fstack-protector", "-fstack-protector-strong", "-fstack-protector-all",
		"-fstack-protector-explicit", "-fcf-protection", "-fcf-protection=branch", "-fcf-protection=return",
		"-fcf-protection=full", "-ftrivial-auto-var-init=zero", "-ftrivial-auto-var-init=pattern",
		"-fno-integrated-as" };
	for (const char* refused : kRefused)
	{
		if (arg == refused)
			return true;
	}
	return starts_with(arg, "-fpack-struct=") || starts_with(arg, "-mabi=") ||
		(arg != "-fpatchable-function-entry=0" && starts_with(arg, "-fpatchable-function-entry=")) ||
		(arg != "-mharden-sls=none" && starts_with(arg, "-mharden-sls=")) ||
		(arg != "-mfunction-return=keep" && starts_with(arg, "-mfunction-return=")) ||
		starts_with(arg, "-mindirect-branch=") ||
		(arg != "-mbranch-protection=none" && starts_with(arg, "-mbranch-protection=")) ||
		(arg != "-msign-return-address=none" && starts_with(arg, "-msign-return-address=")) ||
		(arg != "-fzero-call-used-regs=skip" && starts_with(arg, "-fzero-call-used-regs="));
}

bool accepted_flag(const std::string& arg)
{
	return starts_with(arg, "-O") || starts_with(arg, "-g") || starts_with(arg, "-W") || starts_with(arg, "-f") ||
		starts_with(arg, "-m") || arg == "-pedantic" || arg == "-pedantic-errors" || arg == "-w" || arg == "-pipe";
}

bool visibility_option(const std::string& arg, Invocation& invocation)
{
	if (starts_with(arg, "-fvisibility="))
	{
		const std::string spelling = arg.substr(13);
		if (!ir_model::source_visibility(spelling.data(), spelling.size(), &invocation.visibility))
			throw InvocationError("invalid symbol visibility: " + spelling);
	}
	else if (arg == "-fvisibility-inlines-hidden" || arg == "-fno-visibility-inlines-hidden")
		invocation.visibility_inlines_hidden = arg == "-fvisibility-inlines-hidden";
	else
		return false;
	return true;
}

bool parse_dependency_option(const std::vector<std::string>& args, size_t& i, MakeDependencies& options)
{
	const std::string& arg = args[i];
	if (arg == "-M" || arg == "-MM" || arg == "-MD" || arg == "-MMD")
	{
		options.mode = arg == "-M" || arg == "-MM" ? MakeDependencies::Mode::Only : MakeDependencies::Mode::SideFile;
		options.include_system = arg == "-M" || arg == "-MD";
	}
	else if (starts_with(arg, "-Wp,-MD,") || starts_with(arg, "-Wp,-MMD,"))
	{
		options.mode = MakeDependencies::Mode::SideFile;
		options.include_system = starts_with(arg, "-Wp,-MD,");
		options.file = arg.substr(arg.find(',', 4) + 1);
		if (options.file.empty())
			throw InvocationError("missing dependency output file after " + arg);
	}
	else if (arg == "-MP")
		options.phony = true;
	else if (option_value(args, i, "-MF", options.file))
	{
		if (options.file.empty())
			throw InvocationError("missing dependency output file after -MF");
	}
	else
	{
		std::string target;
		const bool quoted = option_value(args, i, "-MQ", target);
		if (!quoted && !option_value(args, i, "-MT", target))
			return false;
		if (target.empty())
			throw InvocationError("empty dependency target");
		options.targets.push_back(quoted ? quote_make_name(target) : std::move(target));
	}
	return true;
}

bool preprocess_option(const std::string& arg, Invocation& invocation)
{
	if (arg == "-E")
		invocation.preprocess_only = true;
	else if (starts_with(arg,"-fdeps-format=") || starts_with(arg,"-fdeps-file=") || starts_with(arg,"-fdeps-target=")) {
        auto& field = starts_with(arg,"-fdeps-format=") ? invocation.module_format :
            starts_with(arg,"-fdeps-file=") ? invocation.module_file : invocation.module_target;
        const auto value=arg.substr(arg.find('=')+1);
        if (value.empty() || !field.empty()) throw InvocationError("empty or duplicate module dependency option: "+arg);
        field=value;
        invocation.preprocess_text=true;
    }
    else if (arg == "-P")
		invocation.preprocess_text = true;
	else if (arg == "-C")
	{
		invocation.preprocess_text = true;
		invocation.preprocessor.keep_comments = true;
	}
	else if (arg == "-dM")
		invocation.dump_macros = true;
	else if (arg == "-H")
		invocation.trace_includes = true;
	else if (arg == "-Wa,--version")
		invocation.assembler_version = true;
	// Assembly diagnostics are already errors in the integrated assembler.
	else if (arg != "-fintegrated-as" && arg != "-Wa,--fatal-warnings" && arg != "-Wa,--no-fatal-warnings")
		return false;
	return true;
}

void configure_target_headers(const Invocation& invocation, PreprocessorOptions& options, StandardIncludes includes)
{
	configure_target_environment(options, invocation.target, invocation.wasm_atomics);
    if(!invocation.native_sdk.root.empty()) return;
	if (target_model::is_wasm(invocation.target))
		add_wasm_headers(options, invocation.sysroot, invocation.resource_directory, includes);
	else if (target_model::is_aarch64(invocation.target) && !invocation.wasm_link.requested() &&
		invocation.wasm_stack_size == 0 && !invocation.wasm_atomics_explicit)
		add_aarch64_headers(options, invocation.sysroot, invocation.resource_directory, includes);
	else if (!invocation.sysroot.empty() || !invocation.resource_directory.empty() || invocation.wasm_stack_size != 0 ||
		(invocation.wasm_atomics_explicit && invocation.wasm_atomics) || invocation.wasm_link.requested())
		throw InvocationError("target runtime directory/options currently require a Wasm target");
}

Input source_input(const std::string& name)
{
	const Input::Kind kind = object_name(name) ? Input::Kind::Object
		: ends_with(name, ".S")                ? Input::Kind::Assembly
		: ends_with(name, ".lowir")            ? Input::Kind::LowIR
											   : Input::Kind::Source;
	return Input{ kind, name, false, kind == Input::Kind::Object && ends_with(name, ".obj") };
}

void input_language(Invocation& invocation)
{
	if (invocation.source_language.empty())
		return;
	for (Input& input : invocation.inputs)
		if (input.kind == Input::Kind::Source || input.kind == Input::Kind::Assembly)
			input.kind = invocation.source_language == "assembler-with-cpp" ? Input::Kind::Assembly
																			: Input::Kind::Source;
}

uint32_t parse_wasm_stack_size(const std::string& size)
{
	uint64_t bytes = 0;
	for (char digit : size)
	{
		if (digit < '0' || digit > '9' || bytes > 0x7fffffffu / 10)
			throw InvocationError("invalid Wasm stack size");
		bytes = bytes * 10 + static_cast<unsigned>(digit - '0');
	}
	if (bytes == 0 || bytes > 0x7fffffffu || bytes % 16 != 0)
		throw InvocationError("Wasm stack size must be a positive multiple of 16 below 2 GiB");
	return static_cast<uint32_t>(bytes);
}

void configure_compile_output(Invocation& invocation, bool assembly_output)
{
	if (invocation.preprocessor.keep_comments && !invocation.preprocess_only &&
		invocation.dependencies.mode != MakeDependencies::Mode::Only)
		throw InvocationError("-C requires preprocessing output");
	if (invocation.emit_lowir && !assembly_output)
		throw InvocationError("-emit-lowir requires -S");
	invocation.compile_only = invocation.compile_only || assembly_output;
	invocation.x86_code.assembly_text = assembly_output && !invocation.emit_lowir;
	if (invocation.x86_code.assembly_text && invocation.target != native::Target::Linux &&
		invocation.target != native::Target::AArch64Linux && !target_model::is_wasm(invocation.target))
		throw InvocationError("-S requires a Wasm, ELF x86-64 or ELF AArch64 target");
}

const char* compile_output_suffix(const Invocation& invocation)
{
	return invocation.emit_lowir ? ".lowir" : invocation.x86_code.assembly_text ? ".s" : ".o";
}

void configure_mode_macros(Invocation& invocation, bool optimize_size, unsigned pic_level, unsigned pie_level)
{
	// These macros describe this invocation. Explicit -D/-U retain their
	// precedence over target and optimization defaults.
	std::string mode_macros = invocation.optimizer.level > 0 ? "#define __OPTIMIZE__ 1\n" : "";
	if (invocation.optimizer.level == 0 || !invocation.optimizer.optional_inlining)
		mode_macros += "#define __NO_INLINE__ 1\n";
	if (optimize_size)
		mode_macros += "#define __OPTIMIZE_SIZE__ 1\n";
	if (target_model::is_darwin(invocation.target) && pic_level == 0)
		pic_level = 2;
	if (pic_level != 0)
		mode_macros += "#define __PIC__ " + std::to_string(pic_level) + "\n#define __pic__ " +
			std::to_string(pic_level) + "\n";
	if (pie_level != 0)
		mode_macros += "#define __PIE__ " + std::to_string(pie_level) + "\n#define __pie__ " +
			std::to_string(pie_level) + "\n";
	invocation.preprocessor.command_line.insert(0, mode_macros);
}

void configure_source_preprocessor(const Invocation& invocation, PreprocessorOptions& options, bool inferred_c,
	StandardIncludes includes, const std::string& gcc_install_dir, bool preprocess_only)
{
	configure_source_language(
		invocation.source_language, invocation.standard, invocation.exceptions, options, inferred_c);
    if(invocation.sdk_errno||invocation.sdk_freestanding_headers) {
        if(options.language!=SourceLanguage::Cxx||invocation.c_environment!=CEnvironment::Freestanding)
            throw InvocationError(invocation.sdk_stdio?"Native freestanding stdio component requires explicit C++ -ffreestanding":
                invocation.sdk_freestanding_headers?"Native freestanding headers component requires explicit C++ -ffreestanding":
                "Native freestanding errno component requires explicit C++ -ffreestanding");
        options.cxx_freestanding=true;
    } else if (invocation.native_sdk.root.empty() && invocation.target==native::Target::Linux &&
               options.language==SourceLanguage::Cxx && invocation.c_environment==CEnvironment::Freestanding &&
               includes==StandardIncludes::None && gcc_install_dir.empty() && invocation.compile_only) {
        // Build the first runtime objects before any SDK can exist. This
        // form admits no implicit include paths, installed components or
        // hosted toolchain. An explicitly selected SDK still needs its
        // matching component above.
        options.cxx_freestanding=true;
    } else configure_c_environment(options, invocation.target, invocation.c_environment);
	options.c_contract_by_default = invocation.float_contract == FloatContract::Scoped;
	std::string host_error;
    const bool sdk=!invocation.native_sdk.root.empty();
	if (!add_host_environment(options, invocation.target, (sdk||!invocation.module_provider.empty()||!invocation.module_imports.empty()||!invocation.module_batch.empty()||!invocation.strict_module_manifest.empty())?StandardIncludes::None:includes, gcc_install_dir, host_error))
		throw InvocationError(host_error);
	configure_target_headers(invocation, options, includes);
    if(sdk) {
        options.native_sdk_root=invocation.native_sdk.root;
        options.native_sdk_headers.reserve(invocation.native_sdk.header_inputs.size());
        for(const auto& h:invocation.native_sdk.header_inputs)
            options.native_sdk_headers.push_back({h.path,h.text,{h.device,h.inode}});
        // Explicit, validated SDK path only; -nostdinc continues to suppress
        // all implicit host paths, never the invocation's selected SDK.
        options.system_include_paths.clear();
        options.system_include_paths.push_back(invocation.native_sdk.include_dir);
        if(invocation.native_sdk.core_headers_selected)
            options.system_include_paths.push_back(invocation.native_sdk.core_include_dir);
        if(invocation.native_sdk.system_selected)
            options.system_include_paths.push_back(invocation.native_sdk.system_include_dir);
        if(invocation.native_sdk.network_selected)
            options.system_include_paths.push_back(invocation.native_sdk.network_include_dir);
        if(invocation.native_sdk.errno_selected)
            options.system_include_paths.push_back(invocation.native_sdk.errno_include_dir);
        if(invocation.native_sdk.stdio_selected)
            options.system_include_paths.push_back(invocation.native_sdk.stdio_include_dir);
        if(invocation.native_sdk.freestanding_headers_selected)
            options.system_include_paths.push_back(invocation.native_sdk.freestanding_include_dir);
        if(invocation.native_sdk.cstdlib_selected)
            options.system_include_paths.push_back(invocation.native_sdk.cstdlib_include_dir);
        if(invocation.native_sdk.output_selected)
            options.system_include_paths.push_back(invocation.native_sdk.output_include_dir);
        if(invocation.native_sdk.string_selected)
            options.system_include_paths.push_back(invocation.native_sdk.string_include_dir);
        if(invocation.native_sdk.functional_selected)
            options.system_include_paths.push_back(invocation.native_sdk.functional_include_dir);
        if(invocation.native_sdk.vector_selected)
            options.system_include_paths.push_back(invocation.native_sdk.vector_include_dir);
        if(invocation.native_sdk.platform_selected)
            options.system_include_paths.push_back(invocation.native_sdk.platform_include_dir);
        if(invocation.native_sdk.process_selected)
            options.system_include_paths.push_back(invocation.native_sdk.process_include_dir);
        if(invocation.native_sdk.memory_selected)
            options.system_include_paths.push_back(invocation.native_sdk.memory_include_dir);
        if(invocation.native_sdk.stdexcept_selected)
            options.system_include_paths.push_back(invocation.native_sdk.stdexcept_include_dir);
        if(invocation.native_sdk.worker_selected)
            options.system_include_paths.push_back(invocation.native_sdk.worker_include_dir);
        if(invocation.native_sdk.system_error_selected)
            options.system_include_paths.push_back(invocation.native_sdk.system_error_include_dir);
        if(invocation.native_sdk.fs_paths_selected)
            options.system_include_paths.push_back(invocation.native_sdk.fs_paths_include_dir);
    }
	prune_include_paths(options);
	if (preprocess_only || (!invocation.ordinary_module &&
        (!invocation.module_provider.empty() || !invocation.module_imports.empty())) ||
        !invocation.module_batch.empty() || !invocation.strict_module_manifest.empty())
		options.builtin_declarations.clear();
}

bool native_unwind_tables(const Invocation& invocation, const PreprocessorOptions& options)
{
	return invocation.asynchronous_unwind_tables || invocation.unwind_tables || options.modes.exceptions;
}

void configure_preprocessor(Invocation& invocation, StandardIncludes includes, const std::string& gcc_install_dir)
{
	const MakeDependencies& dependencies = invocation.dependencies;
	if (dependencies.mode == MakeDependencies::Mode::None &&
		(dependencies.phony || !dependencies.file.empty() || !dependencies.targets.empty()))
		throw InvocationError("-MF, -MT, -MQ and -MP require a dependency generation mode");
	const bool preprocess_only = invocation.preprocess_only || dependencies.mode == MakeDependencies::Mode::Only;
	if (!preprocess_only && (invocation.dump_macros || invocation.trace_includes))
		throw InvocationError("-dM and -H require -E");
	const bool infer_language = invocation.source_language.empty() && invocation.standard.empty();
	bool has_c_source = false;
	bool needs_default_language = false;
	for (Input& input : invocation.inputs)
	{
		if (input.name == "-" && !preprocess_only && input.kind != Input::Kind::Assembly)
			throw InvocationError("standard input requires -E or -x assembler-with-cpp");
		if (input.kind == Input::Kind::Assembly)
			invocation.preprocess_text = true;
		if (infer_language && input.kind != Input::Kind::Object && input.kind != Input::Kind::Library)
		{
			input.inferred_c = input.kind == Input::Kind::Source && c_source_filename(input.name);
			has_c_source |= input.inferred_c;
			needs_default_language |= !input.inferred_c;
		}
	}
	if (has_c_source && needs_default_language)
		invocation.c_preprocessor.reset(new PreprocessorOptions(invocation.preprocessor));
	configure_source_preprocessor(invocation, invocation.preprocessor, has_c_source && !needs_default_language,
		includes, gcc_install_dir, preprocess_only);
	if (invocation.c_preprocessor)
		configure_source_preprocessor(
			invocation, *invocation.c_preprocessor, true, includes, gcc_install_dir, preprocess_only);
	if (invocation.target == native::Target::Linux)
		invocation.x86_code.unwind_tables = native_unwind_tables(invocation, invocation.preprocessor);
	invocation.optimizer.has_gnu_sincos = target_model::has_gnu_sincos(invocation.target);
	// Darwin objects are position independent even without an explicit -fPIC.
	if (target_model::is_darwin(invocation.target))
		invocation.position_independent = true;
	if (target_model::is_wasm(invocation.target) && !invocation.sysroot.empty())
		invocation.library_paths.push_back(invocation.sysroot + "/lib/wasm32-wasip1");
}

void configure_x86_target(
	Invocation& invocation, unsigned mode, bool default_lto, bool optimize_size, bool inline_explicit)
{
	if (mode == 16 || mode == 32)
	{
		if (invocation.target != native::Target::Linux && !target_model::is_i386(invocation.target))
			throw InvocationError("legacy x86 modes require a Linux x86 target");
		invocation.target = native::Target::I386Linux;
		invocation.x86_code.code16gcc = mode == 16;
		if (invocation.x86_code.code16gcc && optimize_size)
		{
			invocation.optimizer.minimize_size = true;
			if (!inline_explicit)
				invocation.optimizer.optional_inlining = false;
		}
	}
	if (default_lto && target_model::is_aarch64(invocation.target))
		invocation.whole_source_lto = true;
	else
		invocation.wasm_link.fold_functions = default_lto;
	input_language(invocation);
}

bool link_for_host(const Invocation& invocation)
{
	return !invocation.compile_only && !invocation.preprocess_only && !invocation.syntax_only &&
		invocation.dependencies.mode != MakeDependencies::Mode::Only && !invocation.host_link.internal &&
		host_link_available(invocation.target) &&
		std::none_of(invocation.inputs.begin(), invocation.inputs.end(),
			[](const Input& input) { return input.kind == Input::Kind::LowIR || input.course_object; });
}

bool position_option(const std::string& arg, int& pic, unsigned& pie)
{
	if (arg == "-fPIC" || arg == "-fpic" || arg == "-fPIE" || arg == "-fpie")
	{
		pic = arg == "-fPIC" || arg == "-fPIE" ? 2 : 1;
		pie = arg == "-fPIE" || arg == "-fpie" ? pic : 0;
	}
	else if (arg == "-fno-PIC" || arg == "-fno-pic" || arg == "-fno-PIE" || arg == "-fno-pie")
		pic = pie = 0;
	else
		return false;
	return true;
}

Invocation parse(const std::vector<std::string>& args, const PreprocessorOptions& base)
{
	Invocation invocation;
	invocation.preprocessor = base;
	std::string value;
	std::string forced_includes;
	std::string gcc_install_dir;
	StandardIncludes includes = StandardIncludes::All;
	bool default_lto = false;
	unsigned x86_mode = 0;
	bool optimize_size = false, popcnt_explicit = false, char_signedness_explicit = false, inline_explicit = false;
	int pic_level = -1;
	unsigned pie_level = 0;
	bool assembly_output = false;
	const size_t base_defines = invocation.preprocessor.command_line.size();
	for (size_t i = 0; i < args.size(); ++i)
	{
		const std::string& arg = args[i];
		if (arg == "-c")
			invocation.compile_only = true;
		else if (arg == "-S")
			assembly_output = true;
        else if (arg == "-fcx-safety=strict")
            invocation.native_strict = true;
        else if (starts_with(arg, "-fcx-safety-report=")) {
            const auto file = arg.substr(sizeof("-fcx-safety-report=")-1);
            if (file.empty() || file == "-" || !invocation.safety_report_output.empty())
                throw InvocationError("Native safety report requires one explicit file");
            invocation.safety_report_output = file;
        }
        else if (arg == "-emit-lowir")
            invocation.emit_lowir = true;
        else if(arg=="--strict-program") invocation.strict_program=true;
        else if(starts_with(arg,"--strict-provider=")||starts_with(arg,"--strict-provider-dir=")) {
            auto& out=starts_with(arg,"--strict-provider=")?invocation.strict_provider:invocation.strict_provider_dir;
            const auto value=arg.substr(arg.find('=')+1);
            if(!out.empty()||value.empty()||!std::filesystem::path(value).is_absolute())
                throw InvocationError("Strict provider options require unique absolute paths");
            out=value;
        }
        else if(starts_with(arg,"--strict-module-program=")) {
            const auto path=arg.substr(sizeof("--strict-module-program=")-1);
            if(path.empty()||path=="-"||!invocation.strict_module_manifest.empty())
                throw InvocationError("Strict module program requires one explicit manifest");
            invocation.strict_module_manifest=path;invocation.strict_program=true;
        }
        else if(starts_with(arg,"--sdk-component=")) {
            if(invocation.sdk_core_headers || invocation.sdk_system || invocation.sdk_network || invocation.sdk_errno || invocation.sdk_freestanding_headers ||
               (arg!="--sdk-component=core-headers" && arg!="--sdk-component=system" && arg!="--sdk-component=network" && arg!="--sdk-component=freestanding-errno" &&
                arg!="--sdk-component=freestanding-stdio" && arg!="--sdk-component=freestanding-headers" && arg!="--sdk-component=freestanding-runtime"))
                throw InvocationError("unsupported or duplicate Native SDK compile component");
            invocation.sdk_core_headers=arg=="--sdk-component=core-headers";
            invocation.sdk_system=arg=="--sdk-component=system";
            invocation.sdk_network=arg=="--sdk-component=network";
            invocation.sdk_stdio=arg=="--sdk-component=freestanding-stdio"||arg=="--sdk-component=freestanding-runtime";
            invocation.sdk_freestanding_headers=arg=="--sdk-component=freestanding-headers"||arg=="--sdk-component=freestanding-runtime";
            invocation.sdk_cstdlib=arg=="--sdk-component=freestanding-runtime";
            invocation.sdk_output=invocation.sdk_cstdlib;
            invocation.sdk_functional=invocation.sdk_cstdlib;
            invocation.sdk_platform=invocation.sdk_cstdlib;
            invocation.sdk_process=invocation.sdk_cstdlib;
            invocation.sdk_memory=invocation.sdk_cstdlib;
            invocation.sdk_stdexcept=invocation.sdk_cstdlib;
            invocation.sdk_worker=invocation.sdk_cstdlib;
            invocation.sdk_system_error=invocation.sdk_cstdlib;
            invocation.sdk_fs_paths=invocation.sdk_cstdlib;
            invocation.sdk_errno=arg=="--sdk-component=freestanding-errno"||invocation.sdk_stdio;
        }
        else if(starts_with(arg,"--ownership-facts=")) {
            if(!invocation.ownership_facts.empty())throw InvocationError("duplicate ownership facts output");
            invocation.ownership_facts=arg.substr(18);
        }
        else if(starts_with(arg,"--typed-facts=")||starts_with(arg,"--impact-facts=")||starts_with(arg,"--diagnostic-facts=")) {
            auto& slot=starts_with(arg,"--diagnostic-facts=")?invocation.diagnostic_facts_output:invocation.typed_facts_output;
            const auto value=arg.substr(arg.find('=')+1);
            if(value.empty()||value=="-"||!slot.empty())throw InvocationError("native facts require one explicit output file");
            if(starts_with(arg,"--impact-facts="))invocation.impact_only=true;
            slot=value;
        }
        else if(starts_with(arg,"--cpp2-facts=")) {
            const auto value=arg.substr(sizeof("--cpp2-facts=")-1);
            if(value.empty()||value=="-"||!invocation.cpp2_facts_output.empty())
                throw InvocationError("Native Cpp2 facts require one explicit output file");
            invocation.cpp2_facts_output=value;
        }
        else if(arg=="--native-analysis-completion") {
            if(invocation.analysis_completion)throw InvocationError("duplicate native analysis completion");
            invocation.analysis_completion=true;
        }
        else if(starts_with(arg,"--native-include-trace=")||starts_with(arg,"--native-analysis-facts=")) {
            auto& slot=starts_with(arg,"--native-include-trace=")?invocation.include_trace_output:invocation.analysis_facts_output;
            const auto value=arg.substr(arg.find('=')+1);
            if(value.empty()||value=="-"||!slot.empty())
                throw InvocationError("native observation requires one explicit output file");
            slot=value;
        }
        else if(starts_with(arg,"--dependency-facts=")) {
            const auto value=arg.substr(sizeof("--dependency-facts=")-1);
            if(value.empty()||value=="-"||!invocation.dependency_facts_output.empty())
                throw InvocationError("Native TU dependency facts require one explicit output file");
            invocation.dependency_facts_output=value;
        }
        else if(starts_with(arg,"--module-batch=")||starts_with(arg,"--module-batch-facts=")) {
            auto& slot=starts_with(arg,"--module-batch=")?invocation.module_batch:invocation.module_batch_facts;
            const auto value=arg.substr(arg.find('=')+1);
            if(!slot.empty()||value.empty()||value=="-")throw InvocationError("native module batch requires one explicit manifest and facts path");
            slot=value;
        }
        else if(starts_with(arg,"--module-recheck-private=")||starts_with(arg,"--module-recheck-facts=")) {
            auto& slot=starts_with(arg,"--module-recheck-private=")?invocation.recheck_private:invocation.recheck_facts;
            const auto value=arg.substr(arg.find('=')+1);
            if(value.empty()||value=="-"||!slot.empty())
                throw InvocationError("ordinary recheck needs one private identifier and a distinct facts path");
            slot=value;
        }
        else if(starts_with(arg,"--module-query-facts=")) {
            const auto value=arg.substr(sizeof("--module-query-facts=")-1);
            if(value.empty()||value=="-"||!invocation.module_query_facts.empty())
                throw InvocationError("ordinary module query facts require one explicit output file");
            invocation.module_query_facts=value;
        }
        else if(arg=="--module-ordinary") {
            if(invocation.ordinary_module)throw InvocationError("duplicate --module-ordinary");
            invocation.ordinary_module=true;
        }
        else if(starts_with(arg,"--module-import=")) {
            const auto value=arg.substr(sizeof("--module-import=")-1);
            const auto delim=value.find('=');
            if(delim==std::string::npos||!native_module_name(value.substr(0,delim))||
                delim+1==value.size()||value.substr(delim+1)=="-")
                throw InvocationError("invalid native module BMI mapping");
            if(invocation.module_imports.size()>=kNativeModuleImportLimit)
                throw InvocationError("native module importer mapping budget exceeded");
            const auto name=value.substr(0,delim);
            for(const auto& map:invocation.module_imports)if(map.name==name)
                throw InvocationError("duplicate native module BMI mapping");
            invocation.module_imports.push_back({name,value.substr(delim+1)});
        }
        else if(starts_with(arg,"--module-import-facts=")) {
            const auto value=arg.substr(sizeof("--module-import-facts=")-1);
            if(value.empty()||value=="-"||!invocation.module_import_facts.empty())
                throw InvocationError("native module importer requires one explicit facts file");
            invocation.module_import_facts=value;
        }
        else if(starts_with(arg,"--module-provider=")||starts_with(arg,"--module-bmi=")||starts_with(arg,"--module-facts=")) {
            auto& slot=starts_with(arg,"--module-provider=")?invocation.module_provider:
                       starts_with(arg,"--module-bmi=")?invocation.module_bmi:invocation.module_facts;
            const auto value=arg.substr(arg.find('=')+1);
            if(!slot.empty()||value.empty()||value=="-")throw InvocationError("native module provider requires one explicit value for each option");
            slot=value;
        }
        else if (starts_with(arg,"--native-shared-library=") || starts_with(arg,"--native-library-path="))
        {
            const std::string value=arg.substr(arg.find('=')+1);
            if (value.empty() || value[0]!='/')
                throw InvocationError("shared ABI needs explicit absolute Linux paths");
            if (starts_with(arg,"--native-shared-library="))
                invocation.shared_inputs.libraries.push_back(value);
            else {
                if (!invocation.shared_inputs.runtime_path.empty())
                    throw InvocationError("specify --native-library-path only once");
                invocation.shared_inputs.runtime_path=value;
            }
        }
        else if (starts_with(arg, "--emit-link-facts="))
        {
            const auto file = arg.substr(sizeof("--emit-link-facts=") - 1);
            if (file.empty() || file == "-" || !invocation.link_facts_output.empty())
                throw InvocationError("--emit-link-facts requires one explicit output file");
            invocation.link_facts_output = file;
        }
        else if (starts_with(arg, "--emit-compile-facts="))
        {
            const auto file = arg.substr(sizeof("--emit-compile-facts=")-1);
            if (file.empty() || file == "-" || !invocation.compile_facts_output.empty())
                throw InvocationError("--emit-compile-facts requires one explicit output file");
            invocation.compile_facts_output = file;
        }
        else if (starts_with(arg, "--emit-program-facts=")) {
            const auto file=arg.substr(sizeof("--emit-program-facts=")-1);
            if(file.empty()||file=="-"||!invocation.program_facts_output.empty())
                throw InvocationError("--emit-program-facts requires one explicit output file");
            invocation.program_facts_output=file;
        }
		else if (arg == "-flowir-passes" || arg == "-fno-lowir-passes")
			invocation.lowir_passes = arg == "-flowir-passes";
		else if (machine_code_option(arg, invocation))
			continue;
		else if (position_option(arg, pic_level, pie_level))
			continue;
		else if (arg == "-ffunction-sections" || arg == "-fno-function-sections")
			invocation.function_sections = arg == "-ffunction-sections";
		else if (arg == "-pthread")
			invocation.pthread = true;
		else if (parse_wasm_link_option(args, i, invocation.wasm_link))
			continue;
		else if (arg == "-matomics" || arg == "-mno-atomics")
		{
			invocation.wasm_atomics = arg == "-matomics";
			invocation.wasm_atomics_explicit = true;
		}
		else if (preprocess_option(arg, invocation))
			continue;
		else if (select_standard_includes(arg, includes))
			continue;
		else if (starts_with(arg, "--gcc-install-dir="))
			gcc_install_dir = arg.substr(arg.find('=') + 1);
		else if (starts_with(arg, "-Wl,-z,stack-size="))
			invocation.wasm_stack_size = parse_wasm_stack_size(arg.substr(18));
		else if (arg == "--sysroot" || starts_with(arg, "--sysroot=") || arg == "-resource-dir" ||
			starts_with(arg, "-resource-dir="))
		{
			const bool root = starts_with(arg, "--sysroot");
			const size_t equal = arg.find('=');
			if (equal == std::string::npos && i + 1 >= args.size())
				throw InvocationError("missing directory after " + arg);
			const std::string directory = equal == std::string::npos ? args[++i] : arg.substr(equal + 1);
			if (directory.empty())
				throw InvocationError("empty target directory");
            auto& selected=root?invocation.sysroot:invocation.resource_directory;
            if(!selected.empty()) throw InvocationError("duplicate target directory: "+arg);
            selected=directory;
		}
		else if (arg == "-nostdlib" || arg == "-nodefaultlibs")
		{
			invocation.no_standard_libraries = true;
			invocation.no_startfiles = invocation.no_startfiles || arg == "-nostdlib";
		}
		else if (arg == "-nostartfiles")
			invocation.no_startfiles = true;
		else if (arg == "-include")
		{
			if (i + 1 >= args.size())
				throw InvocationError("missing file after -include");
			// GCC: read after every -D and -U, found from the working
			// directory first.
			forced_includes += "#include \"" + args[++i] + "\"\n";
		}
		else if (starts_with(arg, "-std="))
			invocation.standard = arg.substr(5);
		else if (starts_with(arg, "-fconstexpr-ops-limit="))
			invocation.constexpr_step_limit = constexpr_step_limit(arg);
		else if (starts_with(arg, "-stdlib="))
		{
			if (!host_stdlib_selected(arg.substr(8)))
				throw InvocationError("this compiler was not built for " + arg + " (CPPGM_STDLIB_FLAGS)");
		}
		else if (arg == "-x")
		{
			if (i + 1 >= args.size())
				throw InvocationError("missing language after -x");
			invocation.source_language = args[++i];
		}
		else if (arg == "-fno-exceptions" || arg == "-fexceptions")
			invocation.exceptions = arg == "-fexceptions" ? SourceExceptions::Enabled : SourceExceptions::Disabled;
		else if (visibility_option(arg, invocation))
			continue;
		else if (arg == "-fno-strict-aliasing" || arg == "-fstrict-aliasing")
			invocation.strict_aliasing = arg == "-fstrict-aliasing";
		else if (arg == "-mpopcnt" || arg == "-mno-popcnt")
		{
			invocation.preprocessor.popcnt = arg == "-mpopcnt";
			popcnt_explicit = true;
		}
		else if (x86_code_option(arg, invocation))
			continue;
		else if (arg == "-fno-rtti" || arg == "-frtti")
			invocation.preprocessor.modes.rtti = arg == "-frtti";
		else if (arg == "-fshort-wchar" || arg == "-fno-short-wchar")
			invocation.preprocessor.short_wchar = arg == "-fshort-wchar";
		else if (arg == "-funsigned-char" || arg == "-fno-signed-char" || arg == "-fsigned-char" ||
			arg == "-fno-unsigned-char")
		{
			char_signedness_explicit = true;
			invocation.preprocessor.plain_char_unsigned = arg == "-funsigned-char" || arg == "-fno-signed-char";
		}
		else if (c_environment_option(arg, invocation.c_environment) ||
			trivial_auto_var_init_option(arg, invocation.zero_automatic_variables) ||
			ms_anonymous_structs_option(arg, invocation.preprocessor.ms_anonymous_structs) ||
			source_lex_option(arg, invocation.preprocessor.source_lex) ||
			diagnostic_option(arg, invocation.preprocessor.extension_warnings,
				invocation.preprocessor.warn_system_headers, &invocation.ignore_narrowing))
			continue;
		else if (arg == "--stats")
			invocation.stats = true;
        else if(starts_with(arg,"--native-header-batch=")) {
            if(!invocation.header_batch.empty() || arg.size()==std::strlen("--native-header-batch="))
                throw InvocationError("one header batch output directory is required");
            invocation.header_batch=arg.substr(std::strlen("--native-header-batch="));
        }
        else if(arg=="--stats-header")
            invocation.header_stats=true;
		else if (arg == "--stats-functions")
			invocation.function_census = true;
		else if (starts_with(arg, "-g"))
		{
			const int request = debug_info_request(arg);
			if (request >= 0)
			{
				invocation.debug_info = request != 0;
				invocation.debug_types = debug_type_request(arg) != 0;
			}
		}
		else if (optimization_level(arg) >= 0)
		{
			invocation.optimizer.level = optimization_level(arg);
			optimize_size = arg == "-Os" || arg == "-Oz";
			invocation.optimizer.minimize_size = arg == "-Oz";
			invocation.debug_optimization = arg == "-Og";
		}
		else if (arg == "-flto" || arg == "-flto=full" || arg == "-fno-lto")
		{
			default_lto = arg == "-flto";
			invocation.whole_source_lto = arg == "-flto=full";
		}
		else if (arg == "-fno-inline" || arg == "-finline")
		{
			inline_explicit = true;
			invocation.optimizer.optional_inlining = arg == "-finline";
		}
		else if (arg == "--inline-limit")
		{
			if (i + 1 >= args.size() || !opt::parse_inline_limit(args[++i], invocation.optimizer.limits))
				throw InvocationError("invalid --inline-limit");
		}
		else if (arg == "--verify-passes")
			invocation.optimizer.verify_passes = true;
		else if (arg.compare(0, 16, "--verify-passes=") == 0)
		{
			invocation.optimizer.verify_passes = true;
			invocation.optimizer.verify_dump = arg.substr(16);
		}
		else if (arg == "-fsyntax-only")
			invocation.syntax_only = true;
		else if (arg == "-m16" || arg == "-m32" || arg == "-m64")
			x86_mode = arg == "-m16" ? 16 : arg == "-m32" ? 32 : 64;
		else if (arg == "-o")
		{
			if (i + 1 >= args.size())
				throw InvocationError("missing output file after -o");
			invocation.output = args[++i];
		}
		else if (arg == "--export" || starts_with(arg, "--export=") || starts_with(arg, "-Wl,--export="))
		{
			if (arg == "--export" && i + 1 >= args.size())
				throw InvocationError("missing export name");
			const std::string name = arg == "--export" ? args[++i] : arg.substr(starts_with(arg, "-Wl,") ? 13 : 9);
			if (name.empty())
				throw InvocationError("missing export name");
			invocation.exports.push_back(name);
		}
		else if (arg == "--target" || starts_with(arg, "--target="))
		{
			if (arg == "--target" && i + 1 >= args.size())
				throw InvocationError("missing target after --target");
			const std::string target = arg == "--target" ? args[++i] : arg.substr(9);
			if (!native::parse_target(target, invocation.target))
				throw InvocationError("unsupported target: " + target);
		}
		else if (parse_include_option(args, i, invocation.preprocessor))
			continue;
		else if (option_value(args, i, "-D", value))
		{
			const size_t equals = value.find('=');
            // The public driver injects these two exact compiler definitions.
            // All other user preprocessing is outside the projected grammar.
            if(value!="__CXC__=100"&&value!="__CXC_NATIVE__=1")invocation.cpp2_user_preprocessing=true;
			invocation.preprocessor.command_line += "#define " +
				(equals == std::string::npos ? value + " 1"
											 : value.substr(0, equals) + " " + value.substr(equals + 1)) +
				"\n";
		}
		else if (option_value(args, i, "-U", value)) {
            invocation.cpp2_user_preprocessing=true;
			invocation.preprocessor.command_line += "#undef " + value + "\n";
        }
		else if (option_value(args, i, "-L", value))
			invocation.library_paths.push_back(value);
		else if (option_value(args, i, "-l", value))
			invocation.inputs.push_back(Input{ Input::Kind::Library, value, false, false });
		else if (parse_dependency_option(args, i, invocation.dependencies))
			continue;
		else if (parse_host_link_option(args, i, invocation.inputs.size(), &invocation.host_link))
			continue;
		else if (refused_flag(arg))
			throw InvocationError("unsupported option (it changes the program's meaning): " + arg);
		else if (accepted_flag(arg))
			continue;
		else if (arg != "-" && starts_with(arg, "-"))
			throw InvocationError("unsupported option: " + arg);
		else
			invocation.inputs.push_back(source_input(arg));
	}
	configure_x86_target(invocation, x86_mode, default_lto, optimize_size, inline_explicit);
    if((invocation.sdk_core_headers||invocation.sdk_system||invocation.sdk_network||invocation.sdk_errno||invocation.sdk_freestanding_headers) && (invocation.target!=native::Target::Linux || invocation.sysroot.empty()))
        throw InvocationError("Native SDK component selection requires explicit installed Linux --sysroot");
    if(invocation.target==native::Target::Linux && !invocation.sysroot.empty()) {
        const std::string suffix="/sysroot";
        if(!ends_with(invocation.sysroot,suffix.c_str()) || invocation.sysroot.size()<=suffix.size())
            throw InvocationError("Native --sysroot must be the installed SDK sysroot directory");
        if(invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu ||
           !invocation.resource_directory.empty() || !gcc_install_dir.empty() ||
           invocation.host_link.shared || invocation.host_link.pie>0 || invocation.pthread ||
           invocation.no_standard_libraries || invocation.no_startfiles || invocation.wasm_link.requested())
            throw InvocationError("unsupported options for installed Native SDK CPU static link");
        const std::string prefix=invocation.sysroot.substr(0,invocation.sysroot.size()-suffix.size());
        invocation.native_sdk=discover_native_sdk(prefix,"0.1.0",true,false,invocation.sdk_core_headers,false,invocation.sdk_system,invocation.sdk_network,invocation.sdk_errno,invocation.sdk_stdio,invocation.sdk_freestanding_headers);
        if(!invocation.native_sdk.accepted() || invocation.native_sdk.sysroot!=invocation.sysroot)
            throw InvocationError("Native SDK discovery for --sysroot: "+invocation.native_sdk.error);
        if(invocation.native_sdk.header_inputs.size()!=kNativeSdkHeaderCount+(invocation.sdk_core_headers?kNativeSdkCoreHeaderCount:0)+(invocation.sdk_system?1:0)+(invocation.sdk_network?1:0)+(invocation.sdk_errno?kNativeSdkErrnoHeaderCount:0)+(invocation.sdk_stdio?kNativeSdkStdioHeaderCount:0)+(invocation.sdk_freestanding_headers?kNativeSdkFreestandingHeaderCount:0)+(invocation.sdk_cstdlib?kNativeSdkCstdlibHeaderCount:0)+(invocation.sdk_output?kNativeSdkOutputHeaderCount+kNativeSdkStringHeaderCount+kNativeSdkFunctionalHeaderCount+kNativeSdkVectorHeaderCount+kNativeSdkPlatformHeaderCount+kNativeSdkProcessHeaderCount+kNativeSdkMemoryHeaderCount+kNativeSdkStdexceptHeaderCount+kNativeSdkWorkerHeaderCount+kNativeSdkSystemErrorHeaderCount+kNativeSdkFsPathsHeaderCount:0) ||
           (invocation.sdk_process && invocation.native_sdk.process_archive_image.empty()) ||
           (invocation.sdk_memory && invocation.native_sdk.memory_archive_image.empty()) ||
           (invocation.sdk_stdexcept && invocation.native_sdk.stdexcept_archive_image.empty()) ||
           (invocation.sdk_worker && invocation.native_sdk.worker_archive_image.empty()) ||
           (invocation.sdk_system_error && invocation.native_sdk.system_error_archive_image.empty()) ||
           (invocation.sdk_fs_paths && invocation.native_sdk.fs_paths_archive_image.empty()) ||
           (invocation.sdk_platform && invocation.native_sdk.platform_archive_image.empty()) ||
           (invocation.sdk_functional && invocation.native_sdk.functional_archive_image.empty()) ||
           (invocation.sdk_output && invocation.native_sdk.output_archive_image.empty()) ||
           (invocation.sdk_cstdlib && invocation.native_sdk.cstdlib_archive_image.empty()) ||
           (invocation.sdk_stdio && invocation.native_sdk.stdio_archive_image.empty()) ||
           (invocation.sdk_errno && invocation.native_sdk.errno_archive_image.empty()) ||
           (invocation.sdk_network && invocation.native_sdk.network_archive_image.empty()) ||
           (invocation.sdk_system && invocation.native_sdk.system_archive_image.empty()) ||
           invocation.native_sdk.archive_image.empty())
            throw InvocationError("installed Native SDK input closure was not loaded");
        for(const auto& path:invocation.preprocessor.system_include_paths)
            if(path!=invocation.native_sdk.include_dir)
                throw InvocationError("installed Native SDK cannot use an external system include directory");
        invocation.host_link.internal=true;
    }
	if (invocation.inputs.empty() && invocation.module_batch.empty() && invocation.module_batch_facts.empty() && invocation.strict_module_manifest.empty())
		throw InvocationError("no input files");
	configure_compile_output(invocation, assembly_output);
	// GCC's -pthread defines _REENTRANT ahead of every -D and -U.
	if (invocation.pthread)
		invocation.preprocessor.command_line.insert(base_defines, "#define _REENTRANT 1\n");
	if(!forced_includes.empty())invocation.cpp2_user_preprocessing=true;
	invocation.preprocessor.command_line += forced_includes;
	if (!char_signedness_explicit && invocation.target == native::Target::AArch64Linux)
		invocation.preprocessor.plain_char_unsigned = true;
	if (!popcnt_explicit)
		invocation.preprocessor.popcnt = invocation.preprocessor.sse_level >= 4;
	if (pic_level < 0 && (invocation.host_link.shared || invocation.host_link.pie > 0) && link_for_host(invocation))
	{
		pic_level = 2;
		pie_level = invocation.host_link.shared ? 0 : 2;
	}
	invocation.position_independent = pic_level > 0;
	configure_mode_macros(invocation, optimize_size, std::max(pic_level, 0), pie_level);
	configure_x86_code_options(invocation);
	// Preserve named objects and statement boundaries in the debugging level.
	// Preprocessing still observes GCC's __OPTIMIZE__ for -Og.
	if (invocation.debug_optimization && invocation.debug_types)
		invocation.optimizer.level = 0;
	configure_preprocessor(invocation, includes, gcc_install_dir);
    if(!invocation.native_sdk.root.empty()) {
#if CPPGM_TELEMETRY_ENABLED
        if(invocation.stats)
            std::cerr << "cppgm Native SDK inputs: header_files=" << invocation.native_sdk.header_files
                << " header_bytes=" << invocation.native_sdk.header_bytes
                << " archive_bytes=" << invocation.native_sdk.archive_bytes
                << " archive_members=" << invocation.native_sdk.archive_members
                << " path_probes=" << invocation.native_sdk.path_probes << std::endl;
#endif
        if(!invocation.compile_only && !invocation.syntax_only && !invocation.preprocess_only &&
           invocation.dependencies.mode!=MakeDependencies::Mode::Only)
        {
            if(invocation.sdk_system)
                invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.system_archive,false,false,false,true});
            if(invocation.sdk_network)
                invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.network_archive,false,false,false,false,true});
            // Combined cstdlib has three actual providers and consumes
            // the one shared host allocator from the following FILE archive.
            // Its remaining errno/base dependencies follow both.
            // The selected allocation provider must precede its actual
            // functional exception-base and C allocator dependencies.
            if(invocation.sdk_worker) {
                Input selected{Input::Kind::Object,invocation.native_sdk.worker_archive,false,false};
                selected.sdk_worker=true;invocation.inputs.push_back(std::move(selected));
            }
            if(invocation.sdk_system_error) {
                Input selected{Input::Kind::Object,invocation.native_sdk.system_error_archive,false,false};
                selected.sdk_system_error=true;invocation.inputs.push_back(std::move(selected));
            }

            if(invocation.sdk_fs_paths) {
                Input selected{Input::Kind::Object,invocation.native_sdk.fs_paths_archive,false,false};
                selected.sdk_fs_paths=true;invocation.inputs.push_back(std::move(selected));
            }

            if(invocation.sdk_stdexcept) {
                Input selected{Input::Kind::Object,invocation.native_sdk.stdexcept_archive,false,false};
                selected.sdk_stdexcept=true;invocation.inputs.push_back(std::move(selected));
            }
            if(invocation.sdk_memory) {
                Input selected{Input::Kind::Object,invocation.native_sdk.memory_archive,false,false};
                selected.sdk_memory=true;invocation.inputs.push_back(std::move(selected));
            }
            if(invocation.sdk_process) {
                Input selected{Input::Kind::Object,invocation.native_sdk.process_archive,false,false};
                selected.sdk_process=true;invocation.inputs.push_back(std::move(selected));
            }
            if(invocation.sdk_platform)
                invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.platform_archive,false,false,false,false,false,false,false,false,false,false,true});
            if(invocation.sdk_functional)
                invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.functional_archive,false,false,false,false,false,false,false,false,false,true});
            if(invocation.sdk_output)
                invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.output_archive,false,false,false,false,false,false,false,false,true});
            if(invocation.sdk_cstdlib)
                invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.cstdlib_archive,false,false,false,false,false,false,false,true});
            if(invocation.sdk_stdio)
                invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.stdio_archive,false,false,false,false,false,false,true});
            if(invocation.sdk_errno)
                invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.errno_archive,false,false,false,false,false,true});
            invocation.inputs.push_back({Input::Kind::Object,invocation.native_sdk.runtime_archive,false,false,true});
        }
    }
	return invocation;
}

struct SourceInputs
{
	const Input* begin;
	const Input* end;
};

const PreprocessorOptions& source_group_preprocessor(SourceInputs sources, const Invocation& invocation)
{
	if (invocation.c_preprocessor &&
		std::all_of(sources.begin, sources.end, [](const Input& input) { return input.inferred_c; }))
		return *invocation.c_preprocessor;
	return invocation.preprocessor;
}

SourceInputs source_lto_inputs(const Invocation& invocation)
{
	const Input* end = invocation.inputs.data() + invocation.inputs.size();
	if (!invocation.whole_source_lto)
		return { end, end };
	const auto is_source = [](const Input& input) { return input.kind == Input::Kind::Source; };
	const Input* first = std::find_if(invocation.inputs.data(), end, is_source);
	const Input* after = std::find_if_not(first, end, is_source);
	if (first == after || std::find_if(after, end, is_source) != end)
		throw InvocationError("-flto=full needs consecutive source inputs");
	return { first, after };
}

// The semantic graph's template and evaluation work for a unit's stats
// line (hosted compilations have no --emit-lowir view of it).
struct UnitWork
{
	telemetry::Counter specializations = 0;
	telemetry::Counter instantiated_classes = 0;
	telemetry::Counter instantiated_functions = 0;
	telemetry::Counter instantiated_variables = 0;
	telemetry::Counter constant_evaluations = 0;
	telemetry::Counter constant_steps = 0;
	telemetry::Counter constant_call_builds = 0;
	telemetry::Counter constant_call_reuses = 0;
	telemetry::Counter constant_interpreter_runs = 0;
	telemetry::Counter constant_steps_executed = 0;
	telemetry::Counter constant_steps_reused = 0;
	telemetry::Counter constant_steps_forced = 0;
	telemetry::Counter constant_call_body_requests = 0;
	telemetry::Counter constant_call_body_executions = 0;
	telemetry::Counter constant_memo_requests = 0;
	telemetry::Counter constant_memo_hits = 0;
	telemetry::Counter constant_memo_misses = 0;
	telemetry::Counter constant_memo_saturated = 0;
	telemetry::Counter constant_call_depth_peak = 0;
	telemetry::Counter constant_step_rejections = 0;
	telemetry::Counter constant_depth_rejections = 0;
	telemetry::Counter constant_call_proof_sites = 0;
	telemetry::Counter constant_call_proof_observations = 0;
	telemetry::Counter named_jump_requests = 0, named_jump_label_probes = 0;
	telemetry::Counter named_jump_matches = 0, named_jump_rejections = 0, named_jump_depth_peak = 0;
	telemetry::Counter named_jump_cache_hits = 0, named_jump_cache_misses = 0;
	telemetry::Counter deleted_reason_declarations = 0, deleted_reason_uses = 0;
	telemetry::Counter class_layout_requests = 0;
	telemetry::Counter class_layout_hits = 0;
	telemetry::Counter class_layout_misses = 0;
	telemetry::Counter class_layout_builds = 0;
	telemetry::Counter class_layout_dependency_visits = 0;
	telemetry::Counter class_layout_fields = 0;
	telemetry::Counter class_layout_bases = 0;
	telemetry::Counter layout_work_steps = 0;
	telemetry::Counter empty_layout_conflict_checks = 0;
	telemetry::Counter empty_layout_probes = 0;
	telemetry::Counter virtual_slot_requests = 0;
	telemetry::Counter virtual_slot_hits = 0;
	telemetry::Counter virtual_slot_builds = 0;
	telemetry::Counter resolutions = 0;
	telemetry::Counter candidates = 0;
};

void report_unit(const std::string& path, double front_ms, double back_ms, const native::ObjectStats& stats,
	const UnitWork& work, const native::object::ObjectFile& object,const lower::LoweringCounters& lowered)
{
#if CPPGM_TELEMETRY_ENABLED
	uint64_t bytes = 0;
	for (const native::object::Section& section : object.sections)
		bytes += section.bytes.size();
	std::cerr << "cppgm compile stats " << path << ": functions=" << stats.select.functions
			  << " lowir_instructions=" << stats.select.lowir_instructions
			  << " mir_instructions=" << stats.select.mir_instructions << " code_bytes=" << stats.emit.code_bytes
              << " retained_functions=" << stats.retained_functions
              << " encode_passes=" << stats.emit.encode_passes << " encode_mir_visits=" << stats.emit.encode_mir_visits
              << " relax_sweeps=" << stats.emit.relax_sweeps << " relax_checks=" << stats.emit.relax_checks
              << " relax_offset_queries=" << stats.emit.relax_offset_queries << " relax_prefix_steps=" << stats.emit.relax_prefix_steps
              << " short_branches=" << stats.emit.short_branches << " long_branches=" << stats.emit.long_branches
              << " code_fixups=" << stats.emit.fixups
              << " abi_layout_requests=" << stats.select.abi_layout_requests << " abi_layout_hits=" << stats.select.abi_layout_hits
              << " abi_layout_misses=" << stats.select.abi_layout_misses << " abi_layout_builds=" << stats.select.abi_layout_builds
              << " abi_object_eightbyte_visits=" << stats.select.abi_object_eightbyte_visits
              << " abi_memory_arguments=" << stats.select.abi_memory_arguments << " abi_gpr_parts=" << stats.select.abi_gpr_parts
              << " abi_xmm_parts=" << stats.select.abi_xmm_parts << " abi_stack_parts=" << stats.select.abi_stack_parts
              << " abi_stack_bytes=" << stats.select.abi_stack_bytes << " abi_sret_results=" << stats.select.abi_sret_results
              << " abi_lowered_sret_results=" << stats.select.abi_lowered_sret_results
              << " abi_result_parts=" << stats.select.abi_result_parts
              << " unexpected_fieldwise_plans=" << lowered.unexpected_fieldwise_plans
              << " unexpected_fieldwise_loads=" << lowered.unexpected_fieldwise_loads
              << " unexpected_fieldwise_stores=" << lowered.unexpected_fieldwise_stores
              << " unexpected_fieldwise_getter_reads=" << lowered.unexpected_fieldwise_getter_reads
              << " expected_provider_plans=" << lowered.expected_provider_plans
              << " expected_provider_returns=" << lowered.expected_provider_returns
              << " expected_provider_stores=" << lowered.expected_provider_stores
              << " expected_projection_plans=" << lowered.expected_projection_plans
              << " expected_projection_reads=" << lowered.expected_projection_reads
              << " expected_projection_layout_requests=" << lowered.expected_projection_layout_requests
              << " expected_projection_layout_successes=" << lowered.expected_projection_layout_successes
              << " expected_projection_attempts=" << lowered.expected_projection_attempts
              << " expected_projection_reason=" << lowered.expected_projection_reason
              << " expected_projection_rows=" << lowered.expected_projection_rows
              << " expected_projection_verified=" << lowered.expected_projection_verified
              << " expected_projection_row=" << lowered.expected_projection_row
              << " expected_projection_layout_present=" << lowered.expected_projection_layout_present
              << " expected_projection_layout_complete=" << lowered.expected_projection_layout_complete
              << " expected_projection_layout_state=" << lowered.expected_projection_layout_state
              << " expected_projection_layout_known=" << lowered.expected_projection_layout_known
              << " expected_projection_size=" << lowered.expected_projection_size
              << " expected_projection_align=" << lowered.expected_projection_align
              << " expected_projection_field_known=" << lowered.expected_projection_field_known
              << " expected_projection_field_ordinal=" << lowered.expected_projection_field_ordinal
              << " expected_projection_field_offset_bits=" << lowered.expected_projection_field_offset_bits
              << " function_symbol_requests=" << lowered.function_symbol_requests
              << " function_symbol_hits=" << lowered.function_symbol_hits << " function_symbol_misses=" << lowered.function_symbol_misses
              << " mangled_names=" << lowered.mangled_names
              << " abi_mangle_substitution_lookups=" << lowered.abi_mangle.substitution_lookups
              << " abi_mangle_substitution_hits=" << lowered.abi_mangle.substitution_hits
              << " abi_mangle_substitution_entries=" << lowered.abi_mangle.substitution_entries
              << " abi_mangle_output_bytes=" << lowered.abi_mangle.output_bytes
              << " abi_mangle_entity_references=" << lowered.abi_mangle.entity_references
			  << " sections=" << stats.sections << " symbols=" << stats.symbols << " relocations=" << stats.relocations
			  << " landings=" << stats.landings << " lsdas=" << stats.lsdas << " unwind_bytes=" << stats.unwind_bytes
			  << " eh_walks=" << stats.select.eh_walks << " eh_states=" << stats.select.eh_states
			  << " pruned_functions=" << stats.pruned_functions << " specializations=" << work.specializations
			  << " device_leaf_cpu=" << stats.device_leaf_cpu << " device_leaf_gpu=" << stats.device_leaf_gpu
			  << " device_leaf_fallbacks=" << stats.device_leaf_fallbacks
			  << " instantiated_classes=" << work.instantiated_classes
			  << " instantiated_functions=" << work.instantiated_functions
			  << " instantiated_variables=" << work.instantiated_variables
			  << " constant_evaluations=" << work.constant_evaluations
			  << " constant_steps=" << work.constant_steps
			  << " constant_call_builds=" << work.constant_call_builds
			  << " constant_call_reuses=" << work.constant_call_reuses
			  << " constant_interpreter_runs=" << work.constant_interpreter_runs
			  << " constant_steps_executed=" << work.constant_steps_executed
			  << " constant_steps_reused=" << work.constant_steps_reused
			  << " constant_steps_forced=" << work.constant_steps_forced
			  << " constant_call_body_requests=" << work.constant_call_body_requests
			  << " constant_call_body_executions=" << work.constant_call_body_executions
			  << " constant_memo_requests=" << work.constant_memo_requests
			  << " constant_memo_hits=" << work.constant_memo_hits
			  << " constant_memo_misses=" << work.constant_memo_misses
			  << " constant_memo_saturated=" << work.constant_memo_saturated
			  << " constant_call_depth_peak=" << work.constant_call_depth_peak
			  << " constant_step_rejections=" << work.constant_step_rejections
			  << " constant_depth_rejections=" << work.constant_depth_rejections
			  << " constant_call_proof_sites=" << work.constant_call_proof_sites
			  << " constant_call_proof_observations=" << work.constant_call_proof_observations
		 << " named_jump_requests=" << work.named_jump_requests
		 << " named_jump_label_probes=" << work.named_jump_label_probes
		 << " named_jump_matches=" << work.named_jump_matches
		 << " named_jump_rejections=" << work.named_jump_rejections
		 << " named_jump_depth_peak=" << work.named_jump_depth_peak
		 << " named_jump_cache_hits=" << work.named_jump_cache_hits
		 << " named_jump_cache_misses=" << work.named_jump_cache_misses
		 << " deleted_reason_declarations=" << work.deleted_reason_declarations
		 << " deleted_reason_uses=" << work.deleted_reason_uses
		 << " class_layout_requests=" << work.class_layout_requests
		 << " class_layout_hits=" << work.class_layout_hits
		 << " class_layout_misses=" << work.class_layout_misses
		 << " class_layout_builds=" << work.class_layout_builds
		 << " class_layout_dependency_visits=" << work.class_layout_dependency_visits
		 << " class_layout_fields=" << work.class_layout_fields
		 << " class_layout_bases=" << work.class_layout_bases
		 << " layout_work_steps=" << work.layout_work_steps
		 << " empty_layout_conflict_checks=" << work.empty_layout_conflict_checks
		 << " empty_layout_probes=" << work.empty_layout_probes
		 << " virtual_slot_requests=" << work.virtual_slot_requests
		 << " virtual_slot_hits=" << work.virtual_slot_hits
		 << " virtual_slot_builds=" << work.virtual_slot_builds
			  << " resolutions=" << work.resolutions
			  << " candidates=" << work.candidates << " section_bytes=" << bytes << " front_ms=" << front_ms
			  << " lower_and_object_ms=" << back_ms << " select_ms=" << stats.select_ms
			  << " encode_ms=" << stats.encode_ms << " peak_rss_kb=" << cxc::support::peak_rss_kib() << std::endl;
#endif
}

// --stats-functions: the unit's census lines on standard error.
void report_census(const native::ObjectStats& stats)
{
	if (stats.census_lines.empty())
		return;
	for (const std::string& line : stats.census_lines)
		std::cerr << line << '\n';
	std::cerr.flush();
}

// One translation unit through the whole pipeline into `object`: each
// function definition is encoded as the lowering completes it and its
// LowIR body released; the unit's syntax and semantic graph are released
// before the remaining definitions are encoded and the object is built.
// Optimizes `program` at the invocation's level (a course object's
// thunks given their targets: OptimizerOptions::inline_thunk_targets). A
// jump thunk is then what its optimized body says: Program::jump_thunks,
// not in the LowIR text, is recognized again from the bodies as an object
// compile of the optimized LowIR recognizes it
// (native::recover_jump_thunks), so a thunk whose target was inlined into
// it is encoded as written, and a host object is the one compiled from
// the optimized text (lowiropt and --emit-lowir keep thunks as lowered).
void optimize_unit(
	lowir::Program& program, const Invocation& invocation, native::EhModel eh_model, SourceLanguage language)
{
    if (invocation.optimizer.level == 0 || !invocation.lowir_passes)
        return;
    const auto device=invocation.preprocessor.source_lex.compile_device;
    if(device!=cxc::gpu_compile::Device::cpu) {
        const auto folded=cxc::gpu_compile::fold_native_program_literals(program,device);
        if(!folded.error.empty()) throw InvocationError("native device LowIR folding: "+folded.error);
        if(invocation.stats)
            std::cerr<<"cxc LowIR device stages: functions="<<folded.functions
                <<" rewritten="<<folded.rewritten<<" skipped="<<folded.skipped
                <<" dead="<<folded.dead_values_removed<<" dead-skipped="<<folded.dead_values_skipped
                <<" branches="<<folded.known_branches_rewritten<<" branch-skipped="<<folded.known_branches_skipped
                <<" branch-limit="<<folded.branch_limits
                <<" gpu="<<folded.gpu_batches<<" cpu="<<folded.cpu_batches
                <<" fallback="<<folded.fallbacks<<std::endl;
    }
    opt::OptimizerOptions options = invocation.optimizer;
	options.inline_thunk_targets = eh_model == native::EhModel::Course;
	options.prune_private_c_data = language == SourceLanguage::C;
	opt::optimize_program(program, options, nullptr);
	program.jump_thunks.clear();
	if (!target_model::is_aarch64(invocation.target))
		native::recover_jump_thunks(program, eh_model);
}

void write_side_dependencies(
	const Invocation& invocation, const std::string& path, const std::vector<std::string>& headers);
std::string default_output_name(const Invocation& invocation, const Input& input);
std::string side_dependencies_path(const Invocation& invocation, const std::string& path);

void record_native_diagnostic(const Invocation& invocation,std::string_view stage,std::string_view message,
    const SourcePositions* positions=nullptr,uint32_t location=kNoLocation,std::string_view code={})
{
    if(invocation.diagnostic_result)
        invocation.diagnostic_result->add(stage,"error",message,positions,location,code);
}

bool strict_result(const Invocation& invocation, const NativeStrictReport& report)
{
    for (const auto& d : report.findings) {
        std::cerr << "ERROR: " << d.file << ':' << d.line << ':' << d.column
                  << " [" << d.code << "] " << d.message << '\n';
        if(invocation.diagnostic_result) {
            std::optional<NativeDiagnosticPoint> point;
            if(!d.file.empty()&&d.line&&d.column)point=NativeDiagnosticPoint{d.file,d.line,d.column,{}};
            invocation.diagnostic_result->add_at("strict","error",d.message,std::move(point),d.code);
        }
    }
    if (!report.publish(invocation.safety_report_output)) {
        std::cerr << "ERROR: cannot publish native safety report " << invocation.safety_report_output << '\n';
        return false;
    }
    const bool accepted=report.accepted();
    if(!accepted&&invocation.report_strict_rejected)*invocation.report_strict_rejected=true;
    return accepted;
}

// Reuse the read-only, typed LowIR scalar initialization dataflow. A graph
// failure, unsupported access or mismatch between checked source definitions
// and actual lowering is a rejection, not an empty successful report.
struct StrictObjectLayout {
    std::vector<cxc::gpu_compile::LowirObjectFieldRegion> fields;
    cxc::gpu_compile::LowirEmptyStorage empty;
};
using StrictObjectRegions = std::unordered_map<uint32_t,StrictObjectLayout>;
using StrictMutableRegions=std::unordered_map<uint32_t,cxc::gpu_compile::LowirMutableAliases>;
struct StrictIntegerOperation {
    lowir::InstId instruction;
    lowir::SlotId enum_record_slot=lowir::kNoId;
    bool mixed_nested_enum=false;
};
using StrictIntegerFunctions=std::unordered_map<uint32_t,std::vector<StrictIntegerOperation>>;
bool empty_strict_program(const lowir::Program& p)
{
    return !p.assembly && p.symbols.empty() && p.order.empty() && p.globals.empty() &&
        p.functions.empty() && p.data_items.empty() && p.aliases.empty() &&
        p.function_bindings.empty() && p.equivalent_entries.empty();
}

// Only these numeric per-Program identities survive lower_source. Source
// ownership is established while the graph, the selected callees and the
// parameter bindings are live. Neither a symbol name nor the ABI envelope
// can distinguish two different records with the same object representation.
struct StrictIntegral {
    cxc::gpu_compile::NativeIntegralContracts table;
    std::unordered_map<uint32_t,lowir::SymbolId> by_index;
    std::unordered_map<lowir::SymbolId,std::unordered_set<lowir::InstId>> operations;
    native::NativeStrictArithmeticAbi abi;
};

struct StrictByte {
    cxc::gpu_compile::NativeByteContracts table;
    std::unordered_map<uint32_t,lowir::SymbolId> by_index;
    native::NativeStrictArithmeticAbi abi;
};

struct StrictParser {
    sema::NativeParserInterface interface;
    cxc::gpu_compile::NativeParserForwardContracts forward;
    cxc::gpu_compile::NativeParserForwardEffects forwarded;
    cxc::gpu_compile::NativeParserContracts table;
    std::unordered_map<uint32_t,lowir::SymbolId> by_index;
    std::unordered_map<lowir::SymbolId,cxc::gpu_compile::NativeParserEffects> effects;
    std::unordered_map<lowir::SymbolId,cxc::gpu_compile::NativeStringEffects> readers;
    unsigned calls=0,literals=0;
};

struct StrictPairs {
    StrictParser parser;
    StrictIntegral integral;
    StrictByte bytes;
    cxc::gpu_compile::NativePairContracts contracts;
    std::unordered_map<uint32_t,lowir::SymbolId> by_index;
    std::unordered_map<lowir::SymbolId,cxc::gpu_compile::NativePairEffects> effects;
};

struct StrictPairSource {
    using Function=sema::FunctionEntity;
    std::unordered_map<const Function*,uint32_t> functions;
    std::unordered_map<const sema::ClassEntity*,uint32_t> records;
    std::size_t budget=1u<<18;

    bool record(const sema::Type* t,StrictPairs& state,uint32_t& id) {
        using namespace cxc::gpu_compile;
        if(!t||t->kind!=sema::TypeKind::Class||!t->canonical||t->cv||t->transparent_union()||
           t->target!=target_model::Target::Linux||!t->entity||t->entity->kind!=sema::EntityKind::Class)
            return false;
        const auto* cls=sema::ClassOf(t);
        if(!cls||!cls->type||cls->type->canonical!=t->canonical||!cls->scope||cls->scope->entity!=cls||
           !cls->complete||cls->key!=TokenKind::KW_STRUCT||cls->bases||cls->base_count||cls->dynamic||
           cls->packed||cls->pack||cls->may_alias||cls->contains_volatile_or_union||cls->contains_volatile||
           cls->member_count!=2||cls->layout!=sema::FactState::Done||cls->size!=16||cls->alignment!=8)
            return false;
        const auto existing=records.find(cls);
        if(existing!=records.end()) {id=existing->second;return true;}
        if(records.size()>=256)return false;
        const auto* first=cls->members;
        const auto* second=cls->last_member;
        if(!first||!second||first->next!=second||second->next||first->variable==second->variable)return false;
        const auto field=[&](const sema::DataMember* m,unsigned ordinal,FundamentalType kind) {
            const auto* entity=m->variable;
            if(!entity||entity->kind!=sema::EntityKind::Variable||!entity->name||entity->owner!=cls->scope||
               m->access!=sema::Access::Public||m->ordinal!=ordinal||m->offset!=64*ordinal||
               m->packed||m->bit_field||m->overlapping)return false;
            const auto* variable=static_cast<const sema::VariableEntity*>(entity);
            const auto* type=entity->type;
            return variable->member&&!variable->is_static&&!variable->is_mutable&&variable->data_member==m&&
                type&&type->kind==sema::TypeKind::Fundamental&&!type->cv&&type->target==t->target&&
                type->fundamental==kind&&FundamentalTypeSize(kind,t->target)==(kind==FundamentalType::Bool?1:8);
        };
        const bool padded=field(second,1,FundamentalType::Bool);
        if(!field(first,0,FundamentalType::UnsignedLongInt)||
           (!padded&&!field(second,1,FundamentalType::UnsignedLongInt)))return false;
        id=static_cast<uint32_t>(records.size());
        // An ordinal is unique only within its exact declaring class.
        const NativePairRecord layout{padded?NativePairLayout::u64_bool:NativePairLayout::u64_u64,
            uint32_t(cls->size),uint32_t(cls->alignment),2*id+first->ordinal,2*id+second->ordinal,
            uint32_t(first->offset/8),uint32_t(second->offset/8)};
        return records.emplace(cls,id).second&&state.contracts.records.emplace(id,layout).second;
    }

    bool definition(const Function* f,uint32_t index,lowir::SymbolId symbol,
                    const lowir::Program& program,StrictPairs& state) {
        const auto* type=f->type->canonical;
        const auto& fn=program.functions[index];
        const auto& sig=program.signatures[fn.signature];
        if(!f->scope||!f->defined||!f->body||!f->body->body||f->member||f->templated||f->primary||
           type->kind!=sema::TypeKind::Function||type->variadic||!type->element||!type->params||
           !type->param_count||type->param_count>3||!fn.body||fn.body->parameter_count!=type->param_count||
           sig.parameter_count!=type->param_count||sig.first_parameter>program.parameters.size()||
           sig.parameter_count>program.parameters.size()-sig.first_parameter||
           sig.boundary.arity!=ir_model::CAM_FIXED||fn.body->temps.size()<sig.parameter_count||
           fn.body->slots.size()<sig.parameter_count)return false;
        cxc::gpu_compile::NativePairFunction contract;
        contract.source=functions.at(f);contract.signature=fn.signature;
        const auto* result=type->element;
        const auto object=lowir::Type::object(16,3);
        if(result->kind==sema::TypeKind::Fundamental) {
            if(result->fundamental!=FundamentalType::Bool||result->cv||sig.boundary.result_classes||
               sig.result!=lowir::Type::scalar(lowir::TypeKind::U8))return false;
        } else if(!record(result,state,contract.result)||sig.result!=object)return false;
        // FunctionLowering allocates each direct parameter home in the order
        // of the actual bindings, before any local or outgoing temporary.
        const auto& body=*fn.body;
        if(body.layout.empty()||body.layout.front()>=body.blocks.size())return false;
        auto entry=body.blocks[body.layout.front()].first;
        uint32_t i=0;
        for(const auto* b=f->scope->bindings;b;b=b->next) {
            if(!budget)return false;
            --budget;
            if(b->kind!=sema::BindingKind::Parameter)continue;
            const auto* e=b->entity;
            if(i>=type->param_count||!e||e->kind!=sema::EntityKind::Parameter||!b->name||
               b->declared_in!=f->scope||e->owner!=f->scope||b->name!=e->name||!b->type||!e->type||
               !type->params[i]||b->type->canonical!=type->params[i]->canonical||
               e->type->canonical!=type->params[i]->canonical)return false;
            uint32_t record_id=lowir::kNoId;
            if(!record(type->params[i],state,record_id))return false;
            const auto& param=program.parameters[sig.first_parameter+i];
            if(param.type!=object||param.pass!=ir_model::PPM_DIRECT||param.object_bytes||
               !param.name||param.name>=program.names.size()||std::strcmp(program.spelling(param.name),b->name->spelling)!=0||
               lowir::own_name(body.temps[i])!=param.name||lowir::own_name(body.slots[i])!=param.name||
               body.slots[i].type!=object||entry>=body.instructions.size())return false;
            // In particular, swapping two same-class incoming values must
            // not pass merely because both storage types and extents agree.
            const auto& home=body.instructions[entry];
            if(home.op!=lowir::Opcode::Addr||home.ops[0]!=lowir::Value::slot(i)||
               home.next>=body.instructions.size())return false;
            const auto& copy=body.instructions[home.next];
            if(copy.op!=lowir::Opcode::CopyObject||copy.ops[0]!=lowir::Value::temp(i)||
               copy.ops[1]!=lowir::Value::temp(home.result))return false;
            entry=copy.next;
            contract.parameters.push_back(record_id);
            ++i;
        }
        return i==type->param_count&&state.by_index.emplace(index,symbol).second&&
            state.contracts.functions.emplace(symbol,std::move(contract)).second;
    }

    // A directly returned class value is lowered in the return statement's
    // debug scope. Permit that site only for the exact selected call.
    static uint32_t return_site(const sema::NativeStrictCallEdge& edge) {
        const auto& items=edge.caller->body->body->items;
        if(items.size) {
            const auto* last=items[items.size-1];
            if(last&&last->kind==syntax::StmtKind::Return) {
                const auto* value=static_cast<const syntax::ValueStmt*>(last)->value;
                if(value&&value->kind==syntax::ExprKind::Call&&value->location==edge.location&&
                   value->facts&&value->facts->entity==edge.callee&&(value->facts->flags&sema::kDirectCall))
                    return last->location;
            }
        }
        return UINT32_MAX;
    }

    bool calls(const std::vector<sema::NativeStrictCallEdge>& edges,
               const std::unordered_map<const Function*,uint32_t>& emitted,
               const lowir::Program& program,const SourcePositions& positions,
               StrictPairs& state,NativeStrictReport::PairSummary& counts) {
        auto& contracts=state.contracts.functions;
        if(contracts.size()!=functions.size()||edges.size()>32768)return false;
        std::unordered_map<uint32_t,std::vector<uint32_t>> pending;
        for(uint32_t i=0;i<edges.size();++i) {
            const auto& edge=edges[i];
            if(!functions.count(edge.caller)||!functions.count(edge.callee)||edge.location==UINT32_MAX||
               !emitted.count(edge.caller)||!emitted.count(edge.callee))return false;
            const auto target=emitted.at(edge.callee);
            if(!contracts.count(target))return false;
            const auto& callee=contracts.at(target);
            counts.arguments+=callee.parameters.size();
            if(callee.result!=lowir::kNoId)++counts.results;
            pending[emitted.at(edge.caller)].push_back(i);
        }
        counts.records=state.contracts.records.size();
        for(const auto& [entity,symbol]:emitted) {
            if(symbol>=program.symbols.size())return false;
            const auto index=program.symbols[symbol].detail;
            if(index>=program.functions.size()||!program.functions[index].body)return false;
            const auto& body=*program.functions[index].body;
            if(body.instructions.size()>budget)return false;
            budget-=body.instructions.size();
            auto found=contracts.find(symbol);
            const bool pair=found!=contracts.end();
            if(pair) {
                if(!functions.count(entity)||found->second.source!=functions.at(entity))return false;
                counts.inputs+=found->second.parameters.size();
                if(found->second.result!=lowir::kNoId)++counts.result_functions;
            }
            for(lowir::InstId i=0;i<body.instructions.size();++i) {
                const auto& ins=body.instructions[i];
                if(ins.op!=lowir::Opcode::Call)continue;
                const auto target=ins.ops[0];
                const bool selected=target.is(lowir::ValueKind::Symbol)&&contracts.count(target.index);
                if(selected!=pair)return false;
                if(!pair)continue;
                if(!ins.location||ins.location>body.locations.size())return false;
                const auto loc=body.location_of(ins);
                if(!loc.file||loc.file>=program.names.size()||!loc.line||!loc.column)return false;
                const auto matches=[&](uint32_t point) {
                    return point!=UINT32_MAX&&positions.line_of(point)==loc.line&&positions.column_of(point)==loc.column&&
                        positions.file_of(point)==program.spelling(loc.file);
                };
                // Identity first, position second. Reject ambiguous
                // same-position calls instead of consuming an arbitrary one.
                auto& candidates=pending[symbol];
                if(candidates.size()>budget)return false;
                budget-=candidates.size();
                uint32_t match=lowir::kNoId;
                for(uint32_t j=0;j<candidates.size();++j) {
                    const auto& edge=edges[candidates[j]];
                    if(emitted.at(edge.callee)!=target.index)continue;
                    if(!matches(edge.location)&&!(ins.type.is_object()&&matches(return_site(edge))))continue;
                    if(match!=lowir::kNoId)return false;
                    match=j;
                }
                if(match==lowir::kNoId)return false;
                const auto* callee=edges[candidates[match]].callee;
                found->second.calls.push_back({i,target.index,functions.at(callee)});
                candidates[match]=candidates.back();
                candidates.pop_back();
            }
            if(pair&&!pending[symbol].empty())return false;
        }
        return true;
    }
};


#include "driver/native_strict_integral.inc"
#include "driver/native_strict_byte.inc"
#include "driver/native_strict_parser.inc"
#include "driver/native_strict_integral_numeric.inc"

// The existing ABI validator checks register parts and frame homes. The
// object decoder checks their exact instruction fields and relocations. Join
// those observations to the same retained LowIR owners, never to names alone.
bool check_strict_pair_machine(const StrictPairs& state,
    const std::vector<native::MachineFunctionRange>& retained,const std::vector<uint32_t>& pruned,
    const native::NativeStrictMachineResult& machine,NativeStrictReport::PairSummary& out)
{
    using Kind=native::NativeStrictPairKind;
    const auto& functions=state.contracts.functions;
    if(functions.empty()||out.verified||state.effects.size()!=functions.size()||
       machine.transfer_plan_checks!=retained.size())return false;
    std::unordered_map<uint32_t,uint32_t> symbols;
    for(const auto& range:retained) {
        if(functions.count(range.lowir_symbol)) {
            if(!symbols.emplace(range.lowir_symbol,range.object_symbol).second)return false;
        } else if(!range.transfers.pairs.empty())return false;
    }
    for(const auto symbol:pruned)if(functions.count(symbol))++out.pruned;
    if(symbols.size()+out.pruned!=functions.size())return false;
    for(const auto& range:retained) {
        const auto owner=functions.find(range.lowir_symbol);
        if(owner==functions.end())continue;
        const auto it=state.effects.find(range.lowir_symbol);
        const auto& transfer=range.transfers;
        const auto& calls=owner->second.calls;
        if(it==state.effects.end()||transfer.owner!=range.lowir_symbol||transfer.calls.size()!=calls.size())
            return false;
        const auto& effects=it->second;
        std::size_t inputs=0,arguments=0,results=0,returns=0;
        for(const auto& event:transfer.pairs) {
            switch(event.kind) {
            case Kind::Entry:++inputs;break;
            case Kind::Argument:++arguments;break;
            case Kind::Result:++results;break;
            case Kind::Return:++returns;break;
            case Kind::Copy:++out.machine_copies;break;
            default:return false;
            }
        }
        if(inputs!=effects.inputs||arguments!=effects.arguments||results!=effects.results||
           returns!=effects.returns||calls.size()!=effects.calls)return false;
        for(std::size_t i=0;i<calls.size();++i) {
            const auto& actual=transfer.calls[i];
            const auto target=symbols.find(calls[i].target);
            if(actual.tail||actual.target!=calls[i].target||target==symbols.end()||
               target->second!=actual.object_symbol)return false;
        }
        ++out.retained;
        out.machine_entries+=inputs;out.machine_arguments+=arguments;
        out.machine_calls+=calls.size();out.machine_results+=results;out.machine_returns+=returns;
    }
    // Frame Copy counts MOVUPS observations. It need not equal CopyObject:
    // register spills and scalarized field copies follow other paths.
    out.verified=out.machine_entries==machine.pair_entries&&out.machine_arguments==machine.pair_arguments&&
        out.machine_calls<=machine.direct_transfer_checks&&out.machine_results==machine.pair_results&&
        out.machine_returns==machine.pair_returns&&out.machine_copies==machine.pair_copies;
    return out.verified;
}


void check_strict_initialization(const lowir::Program& program, const std::string& path,
    NativeStrictReport& report, const StrictObjectRegions& objects,const StrictMutableRegions& mutable_regions,
    StrictPairs& pairs,const sema::NativeStrictSummarySet* summary=nullptr)
{
    using namespace cxc::gpu_compile;
    const auto location = [&](const lowir::DebugLocation& loc, const std::string& code,
                              const std::string& message, bool unsupported) {
        return NativeStrictDiagnostic{code, message,
            loc.file && loc.file < program.names.size() ? program.spelling(loc.file) : path,
            loc.line, loc.column, unsupported};
    };
    // The native producer's actual constructed IR must be structurally
    // and type valid before any graph result counts as a Strict proof.
    lowir::Diagnostic invalid;
    if (!lowir::validate_constructed_program(program,invalid)) {
        lowir::DebugLocation loc{};
        if (invalid.function < program.symbols.size()) {
            const auto& symbol = program.symbols[invalid.function];
            if (symbol.kind == lowir::SymbolKind::FunctionDefinition && symbol.detail < program.functions.size()) {
                const auto& function = program.functions[symbol.detail];
                loc = function.location;
                if (function.body && invalid.inst < function.body->instructions.size())
                    loc = function.body->location_of(function.body->instructions[invalid.inst]);
            }
        }
        report.findings.push_back(location(loc,"CXN0001","invalid constructed LowIR: " + lowir::describe(program,invalid),true));
        return;
    }
    report.validated_lowir = true;
    LowirTlsRegions tls_regions;
    std::unordered_map<uint32_t,std::pair<std::size_t,std::size_t>> tls_counts;
    std::unordered_map<uint32_t,uint32_t> tls_function_symbols;
    for(const auto& tls:report.tls_identities)
        tls_regions.emplace(tls.symbol,lowir::Type::scalar(tls.unsigned_value?lowir::TypeKind::U32:lowir::TypeKind::I32));
    if(!tls_regions.empty())
        for(uint32_t i=0;i<program.symbols.size();++i)
            if(program.symbols[i].kind==lowir::SymbolKind::FunctionDefinition)
                tls_function_symbols.emplace(program.symbols[i].detail,i);
    LowirBorrowContracts borrow_contracts;
    const LowirMutableBoolSymbols direct_mutable(report.mutable_bool_symbols.begin(),report.mutable_bool_symbols.end());
    const bool direct_mutable_mode=!direct_mutable.empty();
    const LowirArrayViewSymbols direct_array_views(report.array_view_symbols.begin(),report.array_view_symbols.end());
    const bool direct_array_mode=!direct_array_views.empty();
    std::vector<std::array<uint32_t,3>> actual_array_view_calls;
    std::vector<std::pair<uint32_t,uint32_t>> actual_array_view_reads;
    if(direct_array_mode&&(summary||direct_mutable_mode||!tls_regions.empty()||direct_array_views.size()!=report.array_view_parameter_checks)) {
        report.findings.push_back(location({},"CXN0001","readonly byte view requires distinct same-TU scope",true));return;
    }
    std::vector<std::array<uint32_t,3>> actual_mutable_bool_calls;
    if(direct_mutable_mode&&(summary||!tls_regions.empty()||direct_mutable.size()!=report.mutable_bool_parameter_checks)) {
        report.findings.push_back(location({},"CXN0001","mutable bool proof requires distinct same-TU scalar context",true));return;
    }
    std::unordered_map<uint32_t,uint32_t> borrow_symbols;
    std::unordered_set<uint64_t> source_edges;
    if(summary) {
        for(const auto& f:summary->functions) {
            std::vector<lowir::Type> types;
            for(auto tag:f.signature.parameters) {
                auto k=tag==5?lowir::TypeKind::I32:tag==6?lowir::TypeKind::U32:tag==7?lowir::TypeKind::U8:lowir::TypeKind::Void;
                types.push_back(lowir::Type::scalar(k));
            }
            borrow_contracts.emplace(f.symbol,std::move(types));
            if(f.symbol>=program.symbols.size()||program.symbols[f.symbol].kind!=lowir::SymbolKind::FunctionDefinition||
               !borrow_symbols.emplace(program.symbols[f.symbol].detail,f.symbol).second) {
                report.findings.push_back(location({},"CXN0001","in-process summary has no unique lowered definition",true));return;
            }
        }
        for(const auto& e:summary->edges)source_edges.insert((uint64_t(e.caller)<<32)|e.callee);
    } else if(direct_mutable_mode||direct_array_mode) {
        // The actual checked source ABI identities are the only admitted
        // pointer contract. Other functions retain scalar value arguments.
        for(const auto& abi:report.abi_source_symbols) {
            if(abi.symbol>=program.symbols.size()) {report.findings.push_back(location({},"CXN0001","missing actual mutable bool source symbol",true));return;}
            const auto& sym=program.symbols[abi.symbol];
            if(sym.kind!=lowir::SymbolKind::FunctionDefinition||sym.detail>=program.functions.size()||
               !program.functions[sym.detail].body||!borrow_symbols.emplace(sym.detail,abi.symbol).second) {
                report.findings.push_back(location({},"CXN0001","mutable bool context lacks distinct actual function body",true));return;
            }
            const auto n=program.functions[sym.detail].body->parameter_count;
            std::vector<lowir::Type> types(n,lowir::Type::scalar(lowir::TypeKind::Void));
            if(direct_mutable.count(abi.symbol)) {
                if(n!=1) {report.findings.push_back(location({},"CXN0001","mutable bool actual body lacks sole parameter",true));return;}
                types[0]=lowir::Type::scalar(lowir::TypeKind::U8);
            }
            if(direct_array_views.count(abi.symbol)) {
                if(n!=2) {report.findings.push_back(location({},"CXN0001","readonly byte view actual body lacks exact parameter arity",true));return;}
                types[0]=lowir::Type::object(4,0);
            }
            borrow_contracts.emplace(abi.symbol,std::move(types));
        }
    }
    std::size_t work_budget = 1u << 20;
    if(report.byte_unit.source_functions&&(summary||direct_mutable_mode||direct_array_mode||!tls_regions.empty()||
       report.provisional_runtime||report.pair.functions||report.integral.source_functions||
       !pairs.contracts.functions.empty()||!pairs.integral.table.functions.empty()||
       pairs.bytes.table.functions.size()!=report.byte_unit.source_functions+1||
       pairs.bytes.by_index.size()!=pairs.bytes.table.functions.size()||
       report.byte_unit.literals.size()+report.private_unsigned.size()!=program.globals.size())) {
        report.findings.push_back(location({},"CXN0001","byte dispatch requires one complete unit",true));return;
    }
    if(report.integral.source_functions&&(summary||direct_mutable_mode||direct_array_mode||!tls_regions.empty()||
       report.provisional_runtime||report.pair.functions||!pairs.contracts.functions.empty()||
       pairs.integral.table.functions.size()!=report.integral.source_functions+1||
       pairs.integral.by_index.size()!=pairs.integral.table.functions.size())) {
        report.findings.push_back(location({},"CXN0001","integral dispatch requires all definitions in the checked unit",true));return;
    }
    if(report.pair.functions&&(summary||direct_mutable_mode||direct_array_mode||!tls_regions.empty()||
       report.provisional_runtime||pairs.contracts.functions.size()!=report.pair.functions||
       pairs.by_index.size()!=report.pair.functions||!pairs.effects.empty())) {
        report.findings.push_back(location({},"CXN0001","pair by-value definitions require a closed same-unit scope",true));return;
    }
    const std::unordered_set<uint32_t> checked(report.runtime_function_indices.begin(),
                                                report.runtime_function_indices.end());
    for (uint32_t index = 0; index < program.functions.size(); ++index) {
        const auto& function = program.functions[index];
        if (!function.body) continue;
        if (!checked.count(index)) {
            report.findings.push_back(location(function.location, "CXN0001",
                "emitted function has no checked source entity", true));
            continue;
        }
        const auto& body = *function.body;
        if(report.provisional_runtime&&index==report.provisional_function_index) {
            report.provisional_lowir=check_native_allocation_lifetime_lowir(program,report.provisional_allocation);
            if(!report.provisional_lowir.covered()||report.provisional_lowir.extent!=report.provisional_extent) {
                report.findings.push_back(location(function.location,"CXN0001",
                    "unsupported provisional allocation Lowered lifetime: "+report.provisional_lowir.unsupported,true));
                continue;
            }
            ++report.initialized_functions;
            // Distinct actual allocation proof counters, not fabricated
            // scalar partition cells/nodes; other bodies use existing CFG.
            continue;
        }
        // Bound the materialized partition graph *before* constructing it.
        // One seed per graph, and at most one node per physical instruction.
        const auto found=objects.find(index);
        static const std::vector<LowirObjectFieldRegion> no_regions;
        const auto& regions=found==objects.end() ? no_regions : found->second.fields;
        const auto* empty=found!=objects.end()&&found->second.empty.slot!=lowir::kNoId?
            &found->second.empty:nullptr;
        const auto pair=report.pair.functions?pairs.by_index.find(index):pairs.by_index.end();
        const bool pair_body=pair!=pairs.by_index.end();
        const auto row=pairs.bytes.by_index.find(index);
        const bool byte_body=row!=pairs.bytes.by_index.end();
        if(byte_body!=bool(report.byte_unit.source_functions)||
           (byte_body&&(pair_body||!regions.empty()||mutable_regions.count(index)||
                       row->second>=program.symbols.size()||program.symbols[row->second].detail!=index))) {
            report.findings.push_back(location(function.location,"CXN0001","byte dispatch storage ownership mismatch",true));return;
        }
        const auto integral=pairs.integral.by_index.find(index);
        const bool integral_body=integral!=pairs.integral.by_index.end();
        if(integral_body!=bool(report.integral.source_functions)||
           (integral_body&&(pair_body||!regions.empty()||mutable_regions.count(index)||
             integral->second>=program.symbols.size()||program.symbols[integral->second].detail!=index))) {
            report.findings.push_back(location(function.location,"CXN0001","integral dispatch storage ownership mismatch",true));return;
        }
        if(pair_body&&(!regions.empty()||mutable_regions.count(index)||pair->second>=program.symbols.size()||
           program.symbols[pair->second].detail!=index)) {
            report.findings.push_back(location(function.location,"CXN0001","pair storage ownership mismatch",true));return;
        }
        auto& parser=pairs.parser;
        const auto binding=parser.by_index.find(index);
        const bool parsed=binding!=parser.by_index.end();
        if(parsed!=(report.parser_source||report.parser_forward)||(parsed&&(pair_body||integral_body||byte_body||empty||!regions.empty()||
           mutable_regions.count(index)||summary||direct_mutable_mode||direct_array_mode||!tls_regions.empty()||
           binding->second>=program.symbols.size()||program.symbols[binding->second].detail!=index))) {
            report.findings.push_back(location(function.location,"CXN0001","counted parser storage ownership mismatch",true));
            return;
        }
        const auto parsed_id=parsed?binding->second:lowir::kNoId;
        bool reader=false;
        if(parsed)for(const auto& role:parser.table.readers.methods)
            if(role.symbol==parsed_id)reader=true;
        if(empty&&(pair_body||integral_body||byte_body||!regions.empty()||mutable_regions.count(index)||
           summary||direct_mutable_mode||direct_array_mode||!tls_regions.empty())) {
            report.findings.push_back(location(function.location,"CXN0001","empty local overlaps another object or borrow protocol",true));return;
        }
        std::size_t facts=regions.size();
        if(integral_body)facts+=2*body.parameter_count;
        if(byte_body)facts+=6*body.parameter_count;
        for (const auto& slot:body.slots) {
            if (slot.type.is_integer() || slot.type.is_float() || slot.type.is_pointer()) ++facts;
            else if((pair_body||integral_body)&&slot.type.is_object())facts+=2;
            else if(byte_body&&slot.type.is_object())facts+=6;
        }
        const auto partitions = std::max<std::size_t>(1, (facts + 63) / 64);
        if (partitions > lowir_slot_init_max_partitions ||
            body.instructions.size() >= work_budget / partitions) {
            report.findings.push_back(location(function.location, "CXN0001",
                "Native Strict initialization work budget exceeded", true));
            break;
        }
        work_budget -= (body.instructions.size() + 1) * partitions;
        if(summary) {
            const auto it=borrow_symbols.find(index);
            if(it==borrow_symbols.end()) { report.findings.push_back(location(function.location,"CXN0001","missing checked function summary",true));continue; }
            for(const auto& ins:body.instructions) if(ins.op==lowir::Opcode::Call) {
                if(ins.ops[0].kind!=lowir::ValueKind::Symbol ||
                   !source_edges.count((uint64_t(it->second)<<32)|ins.ops[0].index)) {
                    report.findings.push_back(location(body.location_of(ins),"CXN0001","actual lowered call lacks checked source summary edge",true));return;
                }
            }
        }
        static const LowirMutableAliases no_mutable;
        const auto m=mutable_regions.find(index);
        const auto& aliases=m==mutable_regions.end()?no_mutable:m->second;
        if((direct_mutable_mode||direct_array_mode)&&!borrow_symbols.count(index)) {
            report.findings.push_back(location(function.location,"CXN0001","missing actual source identity for mutable bool context",true));return;
        }
        NativePairEffects effects{};
        NativeIntegralEffects arithmetic{};
        NativeByteEffects byte_effects{};
        const auto graphs = empty ? lower_closed_empty_slot_init_partitions(body,*empty) :
             report.parser_forward ? lower_native_strict_parser_forward_partitions(program,parsed_id,
                parser.forward,parser.forwarded) :
             reader ? lower_native_strict_string_partitions(program,parsed_id,parser.table.readers,parser.readers[parsed_id]) :
             parsed ? lower_native_strict_parser_partitions(program,parsed_id,parser.table,parser.effects[parsed_id]) :
             byte_body ? lower_native_strict_byte_partitions(program,row->second,
                pairs.bytes.table,byte_effects) :
             integral_body ? lower_native_strict_integral_partitions(program,integral->second,
                pairs.integral.table,arithmetic) :
             pair_body ? lower_native_strict_pair_partitions(program,pair->second,pairs.contracts,effects) :
             summary||direct_mutable_mode||direct_array_mode ? lower_closed_borrow_slot_init_partitions(body,regions,borrow_symbols.at(index),borrow_contracts,aliases,
             direct_mutable_mode?&direct_mutable:nullptr,direct_array_mode?&direct_array_views:nullptr) :
             lower_closed_lexical_slot_init_partitions(body,regions,aliases,tls_regions.empty()?nullptr:&tls_regions);
        if (!graphs.supported()) {
            const auto loc = graphs.unsupported_inst < body.instructions.size()
                ? body.location_of(body.instructions[graphs.unsupported_inst]) : function.location;
            report.findings.push_back(location(loc, "CXN0001",
                "unsupported native initialization coverage: " + graphs.unsupported, true));
            continue;
        }
        if(direct_mutable_mode) {
            for(const auto& [callee,owner]:graphs.mutable_bool_calls)
                actual_mutable_bool_calls.push_back({borrow_symbols.at(index),callee,owner});
            report.mutable_bool_lowir_calls+=graphs.mutable_bool_calls.size();
            report.mutable_bool_lowir_reads+=graphs.mutable_bool_reads;
            report.mutable_bool_lowir_writes+=graphs.mutable_bool_writes;
        }
        if(direct_array_mode) {
            for(const auto& [callee,owner]:graphs.array_view_calls)actual_array_view_calls.push_back({borrow_symbols.at(index),callee,owner});
            for(auto offset:graphs.array_view_read_offsets)actual_array_view_reads.emplace_back(borrow_symbols.at(index),offset);
            report.array_view_lowir_calls+=graphs.array_view_calls.size();
            report.array_view_lowir_reads+=graphs.array_view_read_offsets.size();
            report.array_view_owner_cells+=graphs.array_view_owner_cells;
        }
        report.tls_address_checks+=graphs.tls_addresses;
        for(const auto& [sym,use]:graphs.tls_uses) {
            const auto fn=tls_function_symbols.find(index);
            if(fn==tls_function_symbols.end()) {
                report.findings.push_back(location(function.location,"CXN0001","private TLS access has no checked function identity",true));return;
            }
            report.tls_uses.push_back({fn->second,sym,use.first,use.second});
            auto& count=tls_counts[sym];count.first+=use.first;count.second+=use.second;
            report.tls_lowir_reads+=use.first;report.tls_lowir_writes+=use.second;
        }
        report.closed_alias_reads += graphs.closed_alias_reads;
        report.mutable_alias_writes+=graphs.mutable_alias_writes;
        report.object_memory_regions += graphs.object_regions;
        report.object_field_reads += graphs.object_field_reads;
        report.mixed_union_nested_projections += graphs.mixed_nested_projections;
        report.object_field_writes += graphs.object_field_writes;
        report.cfg_blocks += body.layout.size();
        // Each partition has an identical physical node mapping, with
        // one entry seed. Count physical instructions exactly once.
        report.cfg_instructions += graphs.partitions.front().nodes.size() - 1;
        std::vector<StrictFactsResult> results;
        bool complete = true;
        for (const auto& graph : graphs.partitions) {
            report.cfg_nodes += graph.nodes.size();
            for (const auto& node : graph.nodes)
                report.cfg_edges += node.predecessors.size();
            auto result = analyze_init_facts(graph, Device::cpu, 4096);
            // Measure actual CPU solver work, including work before a
            // convergence-budget rejection; never present it as proof.
            report.cfg_work_steps += result.value.node_visits;
            report.cfg_edge_work_steps += result.value.edge_visits;
            report.cfg_rounds += result.value.rounds;
            report.cfg_schedule_node_steps += result.value.schedule_node_steps;
            report.cfg_schedule_edge_steps += result.value.schedule_edge_steps;
            if (!result) {
                report.findings.push_back(location(function.location, "CXN0001",
                    "native initialization analysis did not complete: " + result.error, true));
                complete = false;
                break;
            }
            ++report.initialization_partitions;
            results.push_back(std::move(result.value));
        }
        if (!complete) continue;
        if(empty) {
            ++report.empty_storage_slots;
            if(empty->value_initialized)++report.empty_storage_clears;
        }
        if(pair_body) {
            if(!pairs.effects.emplace(pair->second,effects).second) {
                report.findings.push_back(location(function.location,"CXN0001","duplicate pair initialization owner",true));return;
            }
            auto& counts=report.pair;
            ++counts.lowir_functions;
            counts.lowir_inputs+=effects.inputs;counts.lowir_arguments+=effects.arguments;
            counts.lowir_calls+=effects.calls;counts.lowir_results+=effects.results;
            counts.lowir_returns+=effects.returns;counts.lowir_copies+=effects.copies;
            counts.padded_copies+=effects.padded_copies;counts.field_copies+=effects.field_copies;
        }
        if(byte_body) {
            auto& counts=report.byte_unit;
            ++counts.lowir_functions;
            counts.lowir_inputs+=byte_effects.inputs;
            counts.lowir_calls+=byte_effects.calls;
            counts.lowir_arguments+=byte_effects.arguments;
            counts.lowir_aggregate_calls+=byte_effects.aggregate_calls;
            counts.lowir_record_calls+=byte_effects.record_calls;
            counts.lowir_copies+=byte_effects.copies;
            counts.lowir_returns+=byte_effects.returns;
            counts.lowir_switches+=byte_effects.switches;
            counts.lowir_cases+=byte_effects.cases;
            counts.lowir_branches+=byte_effects.branches;
            counts.lowir_literals+=byte_effects.literals;
            counts.lowir_literal_bytes+=byte_effects.literal_bytes;
            counts.lowir_field_reads+=byte_effects.field_reads;
            counts.lowir_field_writes+=byte_effects.field_writes;
        }
        if(integral_body) {
            auto& counts=report.integral;
            ++counts.lowir_functions;
            counts.lowir_inputs+=arithmetic.inputs;
            counts.lowir_record_inputs+=arithmetic.record_inputs;
            counts.lowir_outputs+=arithmetic.outputs;
            counts.lowir_calls+=arithmetic.calls;
            counts.lowir_arguments+=arithmetic.arguments;
            counts.lowir_aggregate_calls+=arithmetic.aggregate_calls;
            counts.lowir_output_calls+=arithmetic.output_calls;
            counts.lowir_switches+=arithmetic.switches;
            counts.lowir_cases+=arithmetic.cases;
            counts.lowir_copies+=arithmetic.copies;
            counts.lowir_output_checks+=arithmetic.output_checks;
            counts.lowir_branches+=arithmetic.branches;
            counts.lowir_returns+=arithmetic.returns;
        }
        ++report.initialized_functions;
        for (const auto& d : slot_init_partition_diagnostics(graphs, results)) {
            const auto name = d.slot < body.slots.size() ? body.slots[d.slot].name : 0;
            std::string desc = name && name < program.names.size() ? program.spelling(name) : "";
            if(d.field_offset!=UINT64_MAX) {
                const auto key=std::make_pair(d.slot,d.field_offset);
                const auto it=std::lower_bound(regions.begin(),regions.end(),key,
                    [](const auto& r,const auto& k){return std::make_pair(r.slot,r.byte_offset)<k;});
                if(it!=regions.end() && std::make_pair(it->slot,it->byte_offset)==key) desc+="."+it->name;
            }
            report.findings.push_back(location(d.location, "CXN1003",
                std::string("possibly uninitialized scalar read")+(desc.empty()?"":": "+desc),false));
        }
    }
    if(report.parser_forward&&report.findings.empty()) {
        const auto& state=pairs.parser;
        const auto& f=state.forwarded;
        if(report.validated_lowir&&report.functions==1&&report.initialized_functions==1&&
           state.by_index.size()==1&&state.readers.empty()&&state.effects.empty()&&
           f.inputs==2&&f.arguments==2&&f.calls==1&&f.returns==1&&f.abi.observed()&&
           report.runtime_call_checks==1)report.parser_cpu=true;
        else report.findings.push_back(location({},"CXN0001","incomplete parser forwarding proof",true));
    }
    if(report.parser_source&&report.findings.empty()) {
        const auto& state=pairs.parser;
        std::size_t calls=0,literals=0;
        for(const auto& row:state.readers)calls+=row.second.calls;
        for(const auto& row:state.effects) {
            calls+=row.second.calls;
            literals+=row.second.literals;
        }
        if(report.validated_lowir&&report.functions==7&&report.initialized_functions==7&&
           state.readers.size()==4&&state.effects.size()==3&&state.calls==calls&&state.literals==literals&&
           report.runtime_call_checks==calls)report.parser_cpu=true;
        else report.findings.push_back(location({},"CXN0001","incomplete parser LowIR coverage",true));
    }
    if(report.integral.source_functions&&report.findings.empty()&&
       (!report.validated_lowir||report.initialized_functions!=report.functions||
        !StrictIntegralNumbers{program,pairs.integral,report,{},{},{}}.prove())&&report.findings.empty())
        report.findings.push_back(location({},"CXN0001","incomplete integral dispatch numeric proof or work limit",true));
    if(report.findings.empty()&&!report.pair_source_proved())
        report.findings.push_back(location({},"CXN0001","incomplete source-to-LowIR pair coverage",true));
    if(direct_mutable_mode) {
        std::vector<std::array<uint32_t,3>> expected;
        std::unordered_set<uint32_t> called;
        for(const auto& e:report.mutable_bool_calls) {
            expected.push_back({e.caller,e.callee,e.owner});called.insert(e.callee);
        }
        std::sort(expected.begin(),expected.end());std::sort(actual_mutable_bool_calls.begin(),actual_mutable_bool_calls.end());
        if(expected!=actual_mutable_bool_calls||called!=direct_mutable||
           report.mutable_bool_read_checks!=report.mutable_bool_lowir_reads||
           report.mutable_bool_write_checks!=report.mutable_bool_lowir_writes)
            report.findings.push_back(location({},"CXN0001","actual mutable bool call/owner/read/write identity differs from checked source",true));
    }
    if(direct_array_mode) {
        std::vector<std::array<uint32_t,3>> expected;
        std::unordered_set<uint32_t> called;
        for(const auto& e:report.array_view_calls) {expected.push_back({e.caller,e.callee,e.owner});called.insert(e.callee);}
        auto expected_reads=report.array_view_reads;
        std::sort(expected.begin(),expected.end());std::sort(actual_array_view_calls.begin(),actual_array_view_calls.end());
        std::sort(expected_reads.begin(),expected_reads.end());std::sort(actual_array_view_reads.begin(),actual_array_view_reads.end());
        if(expected!=actual_array_view_calls||expected_reads!=actual_array_view_reads||called!=direct_array_views)
            report.findings.push_back(location({},"CXN0001","actual readonly byte view call/owner/byte offset differs from checked source",true));
    }
    for(const auto& tls:report.tls_identities)
        if(tls_counts[tls.symbol]!=std::make_pair(tls.reads,tls.writes))
            report.findings.push_back(location({},"CXN0001","actual LowIR private TLS access counts disagree with checked source identity",true));
    if(report.empty_translation_unit)
        report.empty_lowir=empty_strict_program(program) && objects.empty() && mutable_regions.empty() &&
                           !summary && report.validated_lowir && report.findings.empty();
    if (report.initialized_functions != report.functions || (!report.functions && !report.empty_source_proved()))
        report.findings.push_back(location({}, "CXN0001",
            "Native Strict requires complete source and lowered-function coverage", true));
}

void check_strict_integer_functions(const lowir::Program& program,const std::string& path,
    NativeStrictReport& report,const StrictIntegerFunctions& functions,const StrictObjectRegions& objects)
{
    uint64_t budget=1u<<20;
    for(uint32_t i=0;i<program.functions.size();++i)if(functions.count(i)) {
        const auto& f=program.functions[i];++report.integer_rule_functions;
        if(!f.body) {report.findings.push_back({"CXN0001","missing actual integer rule function",path,0,0,true});return;}
        const auto& operations=functions.at(i);
        std::unordered_set<lowir::InstId> selected;
        std::unordered_map<lowir::InstId,lowir::SlotId> enum_records;
        std::unordered_set<lowir::InstId> mixed_nested_enums;
        for(const auto& op:operations) {
            if(!selected.insert(op.instruction).second) {
                report.findings.push_back({"CXN0001","duplicate actual integer operation",path,0,0,true});return;
            }
            if(op.enum_record_slot==lowir::kNoId)continue;
            const auto region=objects.find(i);
            // Reconcile with the independently checked source/LowerIR region
            // table AFTER complete initialization/alias proof succeeded.
            size_t matches=0;
            if(region!=objects.end())for(const auto& cell:region->second.fields)
                if(cell.slot==op.enum_record_slot&&cell.byte_offset==0&&!cell.array_element&&
                   cell.type==lowir::Type::scalar(lowir::TypeKind::U8)&&cell.mixed_nested==op.mixed_nested_enum)++matches;
            if(matches!=1||!enum_records.emplace(op.instruction,op.enum_record_slot).second) {
                report.findings.push_back({"CXN0001","enum comparison lacks exact checked local byte region",path,0,0,true});return;
            }
            if(op.mixed_nested_enum)mixed_nested_enums.insert(op.instruction);
        }
        auto r=cxc::gpu_compile::check_native_integer_rules(*f.body,budget,&selected,&enum_records,&mixed_nested_enums);
        report.wide_lowir_comparisons+=r.wide_comparisons;report.wide_lowir_subtractions+=r.wide_subtractions;
        report.wide_lowir_narrowings+=r.wide_narrowings;report.wide_narrow_guard_edges+=r.wide_narrow_guard_edges;
        report.wide_lowir_additions+=r.wide_additions;report.wide_addition_guard_edges+=r.wide_addition_guard_edges;
        report.enum_lowir_comparisons+=r.enum_comparisons;
        report.wide_range_lowir_additions+=r.wide_range_additions;report.wide_range_guard_edges+=r.wide_range_guard_edges;
        report.wide_signed_lowir_comparisons+=r.wide_signed_comparisons;report.wide_signed_lowir_narrowings+=r.wide_signed_narrowings;
        report.wide_signed_lowir_literal_negations+=r.wide_signed_literal_negations;report.wide_signed_guard_edges+=r.wide_signed_guard_edges;
        budget-=r.work_steps;
        report.integer_rule_checks+=r.checks;report.integer_rule_proved+=r.proved;
        report.integer_rule_work_steps+=r.work_steps;report.integer_rule_state_cells+=r.state_cells;
        for(const auto& finding:r.findings){
            const auto loc=finding.instruction<f.body->instructions.size()?f.body->location_of(f.body->instructions[finding.instruction]):f.location;
            const auto file=loc.file&&loc.file<program.names.size()?std::string(program.spelling(loc.file)):path;
            report.findings.push_back({finding.code,finding.message,file,loc.line,loc.column,finding.unsupported});
        }
        if(r.findings.empty()){
            const std::unordered_set<lowir::InstId> proved(r.proved_instructions.begin(),r.proved_instructions.end());
            for(const auto& op:operations)if(!proved.count(op.instruction)) {
                const auto id=op.instruction;
                const auto loc=id<f.body->instructions.size()?f.body->location_of(f.body->instructions[id]):f.location;
                const auto file=loc.file&&loc.file<program.names.size()?std::string(program.spelling(loc.file)):path;
                report.findings.push_back({"CXN0001","typed integer candidate lacks actual proved physical operation",file,loc.line,loc.column,true});
                break;
            }
        }
        if(report.findings.size()>=64)return;
    }
    if(report.wide_comparisons!=report.wide_lowir_comparisons||
       report.wide_subtractions!=report.wide_lowir_subtractions||
       report.wide_narrowings!=report.wide_lowir_narrowings||report.wide_additions!=report.wide_lowir_additions||
       report.enum_comparison_checks!=report.enum_lowir_comparisons+report.unused_inline_enum_functions||
       report.wide_range_additions!=report.wide_range_lowir_additions||
       report.wide_signed_comparisons!=report.wide_signed_lowir_comparisons||report.wide_signed_narrowings!=report.wide_signed_lowir_narrowings||
       report.wide_signed_literal_negations!=report.wide_signed_lowir_literal_negations)
        report.findings.push_back({"CXN0001","actual LP64 comparison/subtraction/narrowing/addition proof differs from typed source operations",path,0,0,true});
}
// Diagnostic-only numeric witness; no semantic entity survives lower_source.
struct ExpectedProviderSelectionProbe {
    lowir::SymbolId layout=lowir::kNoId;
    std::array<uint64_t,6> values{};
    std::array<cxc::gpu_compile::NativeStrictExpectedProviderReturnIdentity,3> identities{};
    cxc::gpu_compile::NativeProgramUnitSites sites;
};
// A false return is still a refusal. Only this internal source-only
// disposition allows the next actual input to be inspected.
struct GroupedExpectedSourceCollection {
    bool provider_pending=false,caller_attempted=false,caller_source_checked=false;
    unsigned lowered_units=0;
    bool candidate_eligible=false,candidate_attempted=false;
    const char* candidate_failure="no-candidate";
    std::array<cxc::gpu_compile::NativeProgramSourceUnitCapture,2> captures{};
    std::array<NativeProgramGroupedPending,2> pending{};
};
void configure_header_analyzer(sema::Analyzer& analyzer, syntax::SyntaxUnit& unit,
    const Invocation& invocation, const PreprocessorOptions& options, bool host_objects)
{
    analyzer.set_source_language(options);
    analyzer.set_atomics_enabled(options.atomics_enabled);
    if(invocation.native_strict&&!invocation.strict_program)analyzer.observe_native_uses();
    if (options.language == SourceLanguage::Cxx)
        analyzer.set_number_dialect(options.literals);
    analyzer.set_hosted(options.driver_language());
    analyzer.set_host_objects(host_objects);
    analyzer.set_cxx_edition(options.cxx_edition, options.diagnose_cxx_extensions());
    analyzer.set_exceptions(options.modes.exceptions);
    analyzer.set_constexpr_step_limit(invocation.constexpr_step_limit);
    analyzer.set_ignore_narrowing(invocation.ignore_narrowing);
    analyzer.set_source_positions(&unit.positions());
}

// Lives through lowering. Every prepared unit is owned by exactly one
// continuation after the checkpoint, including all arenas and diagnostics.
struct PreparedHeaderUnit {
    NativeTuDependencyFacts inputs;
    NativeDiagnosticReport diagnostics;
    syntax::SyntaxUnit unit;
    sema::SemanticGraph graph;
    sema::Analyzer analyzer;
    uint32_t declarations = 0;

    NativeTuDependencyFacts::PrefixCounts prefix{};
    PreparedHeaderUnit(const Invocation& v, const PreprocessorOptions& options,
                       const std::string& path, bool host_objects)
        : unit(options, path, false, &inputs), graph(options.plain_char_unsigned, v.target),
          analyzer(graph, unit.identifiers(), sema::AnalysisMode::Semantics) {
        inputs.source = path;
        inputs.edition = options.cxx_edition;
        diagnostics.source = path;
        unit.observe_diagnostics(&diagnostics, &NativeDiagnosticReport::observe);
        configure_header_analyzer(analyzer, unit, v, options, host_objects);
    }
};

bool lower_source(const Input& input, const Invocation& invocation, lower::ProgramLowering& lowering, UnitWork& work,
	double& front_ms, cxc::support::PhaseMark start, NativeStrictReport* strict = nullptr,
    std::vector<std::string>* strict_dependencies = nullptr, StrictObjectRegions* strict_objects = nullptr,
    StrictMutableRegions* mutable_regions=nullptr,StrictIntegerFunctions* integer_functions=nullptr,
    cxc::gpu_compile::NativeProgramUnitSites* program_sites=nullptr,
    std::optional<ExpectedProviderSelectionProbe>* selection_probe=nullptr,
    GroupedExpectedSourceCollection* expected_collection=nullptr,StrictPairs* pairs=nullptr)
{
	const std::string& path = input.name;
	const PreprocessorOptions& options = invocation.source_preprocessor(input);
	lowering.set_optimized_c_source(
		options.language == SourceLanguage::C && invocation.optimizer.level != 0 && invocation.lowir_passes);
	lowering.set_exceptions(options.modes.exceptions);
	lowering.set_zero_automatic_variables(invocation.zero_automatic_variables);
	{
        if(invocation.dependency_facts_result) {
            auto& facts=*invocation.dependency_facts_result;
            facts.source=path;
            facts.edition=options.cxx_edition;
            facts.strict=invocation.native_strict;
        }
        std::istringstream cpp2_stream;
        const bool cpp2=ends_with(path,".cpp2");
        NativeCpp2Translation local_cpp2;
        NativeCpp2Translation* translated=nullptr;
        if(cpp2) {
            translated=invocation.cpp2_result?invocation.cpp2_result:&local_cpp2;
            std::string raw,error;FileIdentity identity{};
            const bool read=read_native_cpp2_source(path,raw,identity,error);
            if(read&&!translate_native_cpp2(raw,*translated))error=translated->error;
            if(!error.empty()) {
                uint64_t line=1,column=1;
                for(size_t offset=0;offset<std::min<size_t>(translated->error_offset,raw.size());++offset) {
                    if(raw[offset]=='\n'){++line;column=1;}else ++column;
                }
                std::cerr<<"ERROR: "<<path<<':'<<line<<':'<<column<<": "<<error<<'\n';
                if(invocation.diagnostic_result)invocation.diagnostic_result->add_at("parse","error",error,
                    NativeDiagnosticPoint{path,line,column,{}});
                return false;
            }
            if(invocation.dependency_facts_result){
                auto& facts=*invocation.dependency_facts_result;
                facts.content(identity.device,identity.inode,raw);
                facts.input(path,identity.device,identity.inode);
            }
            cpp2_stream.str(translated->generated);
        }
        // Projection contains no directives or macro-dependent identifiers.
        // Drop predefined and command-line macros for this scoped dialect only;
        // the existing semantic target and builtin declaration contract remains.
        std::unique_ptr<PreprocessorOptions> projected;
        if(cpp2){projected=std::make_unique<PreprocessorOptions>(options);projected->command_line.clear();projected->host_predefines.clear();}
        auto* phases=invocation.header_phases;
        cxc::support::ScopedPhase parsing(phases?&phases->frontend:nullptr);
        auto* prepared = invocation.prepared_header;
        std::unique_ptr<syntax::SyntaxUnit> local_unit;
        if(!prepared) local_unit.reset(new syntax::SyntaxUnit(cpp2?*projected:options,path,false,invocation.dependency_facts_result,
                               cpp2?&cpp2_stream:nullptr,cpp2?&translated->map:nullptr));
        auto& unit = prepared ? prepared->unit : *local_unit;
        if(invocation.diagnostic_result)unit.observe_diagnostics(invocation.diagnostic_result,&NativeDiagnosticReport::observe);
        syntax::ModuleIntentDocument provider_document;
        auto* group=invocation.module_program;
        auto* program_unit=group?group->unit(path):nullptr;
        if(group&&!program_unit)throw InvocationError("missing Strict module program source identity");
        NativeModuleBmi program_bmi;
        NativeModuleImportPlan program_import;
        std::vector<NativeModuleImportMapping> program_mappings;
        auto* module_result=program_unit&&program_unit->provider?&program_bmi:invocation.module_result;
        auto* module_import_result=program_unit&&!program_unit->imports.empty()?&program_import:invocation.module_import_result;
        const auto& module_provider=program_unit?program_unit->module:invocation.module_provider;
        if(program_unit)
            for(const auto& name:program_unit->imports)program_mappings.push_back({name,group->sources_by_module.at(name)});
        const auto& module_imports=group?program_mappings:invocation.module_imports;
        const auto* module_registry=group?&group->registry:invocation.batch_registry;
        // The summary's admission set is valid only while the graph is
        // live. Independent providers have an empty set; actual dependent
        // providers and consumers get only their exact imported bindings.
        std::unordered_set<const sema::FunctionEntity*> imported_entities,support_entities,used_support_entities;
        struct ModuleBindingGuard {
            sema::NativeStrictSummarySet* summary;
            const std::unordered_set<const sema::FunctionEntity*>* previous;
            ~ModuleBindingGuard(){if(summary)summary->admitted_module_bindings=previous;}
        } binding_guard{group?invocation.ownership:nullptr,invocation.ownership?invocation.ownership->admitted_module_bindings:nullptr};
        if(group) {
            if(!invocation.ownership)throw InvocationError("Strict module program needs a live source summary");
            invocation.ownership->admitted_module_bindings=&imported_entities;
        }
        const bool provider=module_result!=nullptr;
        const bool importer=module_import_result!=nullptr;
        syntax::OrdinaryModuleGraph ordinary_syntax;
        auto* ordinary=invocation.ordinary_action;
        if(invocation.ordinary_module) {
            if(!ordinary)throw InvocationError("missing ordinary module output transaction");
            ordinary->edition=options.cxx_edition;
            ordinary->exceptions=options.modes.exceptions;
            std::string error;
            if(!ordinary->load(invocation.module_imports,ordinary_syntax,module_provider,path,
                               invocation.dependency_facts_result,error))throw InvocationError(error);
        }
        const bool parsed=prepared ? true : ordinary?unit.parse_ordinary_graph(ordinary_syntax,options,invocation.dependency_facts_result,
                                  invocation.diagnostic_result,&NativeDiagnosticReport::observe):
                          provider?unit.parse_module_provider(provider_document,module_provider,program_unit&&!program_unit->imports.empty()):
                          importer?unit.parse_module_importer(provider_document):unit.parse();
        parsing.finish();
        if(!invocation.program_facts_output.empty()) {
            for(const auto& header:unit.dependency_headers(true))
                if(cxc::gpu_compile::same_compile_facts_path(header,invocation.output)||
                   cxc::gpu_compile::same_compile_facts_path(header,invocation.program_facts_output)) {
                    std::cerr<<"ERROR: program facts output aliases a selected header\n";return false;
                }
        }
        if(!invocation.report_original_outputs.empty()) {
            if(ordinary)for(const auto& node:ordinary_syntax.units)for(const auto& output:invocation.report_original_outputs) {
                if(output.empty())continue;
                const auto aliases=[&](const auto& source){return cxc::gpu_compile::same_compile_facts_path(source,output);};
                if(aliases(node.source)||std::any_of(node.headers.begin(),node.headers.end(),aliases)) {
                    if(invocation.report_alias_invalid)*invocation.report_alias_invalid=true;
                    throw InvocationError("ordinary module output aliases a source or included declaration");
                }
            }
            for(const auto& header:unit.dependency_headers(true))for(const auto& output:invocation.report_original_outputs)
                if(!output.empty()&&cxc::gpu_compile::same_compile_facts_path(header,output)) {
                    if(invocation.report_alias_invalid)*invocation.report_alias_invalid=true;
                    const char* message="native facts output is the same as a selected header";
                    std::cerr<<"ERROR: "<<message<<'\n';record_native_diagnostic(invocation,"driver",message);return false;
                }
        }
        if (!parsed)
		{
			if (const auto* module = unit.unsupported_module())
			{
				InterpretModuleIssue issue;
				issue.present = true;
				issue.exported = module->exported;
				issue.kind = module->kind;
				issue.name = module->name;
				issue.file = unit.positions().file_of(module->location);
				issue.line = unit.positions().line_of(module->location);
				issue.column = unit.positions().column_of(module->location);
				record_interpret_module_issue(std::move(issue));
			}
			std::cerr << "ERROR: " << unit.error() << std::endl;
			return false;
		}
        if(program_unit&&program_unit->support&&!unit.dependency_headers(true).empty()) {
            std::cerr<<"ERROR: Strict module support source does not admit included declarations\n";return false;
        }
        if(importer) {
            uint32_t location;std::string error;
            if(!load_native_module_imports(provider_document,module_imports,options.cxx_edition,
                 *module_import_result,location,error,module_registry)) {
                std::cerr<<"ERROR: "<<unit.describe(location,error.c_str())<<'\n';
                record_native_diagnostic(invocation,"semantic",error,&unit.positions(),location);return false;
            }
        }
        cxc::support::ScopedPhase semantic_phase(phases?&phases->semantic:nullptr);
        std::unique_ptr<sema::SemanticGraph> local_graph;
        if(!prepared) local_graph.reset(new sema::SemanticGraph(options.plain_char_unsigned, invocation.target));
        auto& graph = prepared ? prepared->graph : *local_graph;
        if(!prepared) graph.names.reserve(unit.counters().bindings+(importer?module_import_result->specs.size():0));
        std::unique_ptr<sema::Analyzer> local_analyzer;
        if(!prepared) local_analyzer.reset(new sema::Analyzer(graph, unit.identifiers(), sema::AnalysisMode::Semantics));
        auto& analyzer = prepared ? prepared->analyzer : *local_analyzer;
        if(phases)analyzer.observe_instantiations(&phases->instantiation);
        if(!prepared) configure_header_analyzer(analyzer, unit, invocation, options, lowering.host_objects());
        // Keep the actual call-event sink and imported bindings alive
        // through lowering, while the semantic graph and AST are alive.
        sema::OrdinaryModuleAnalysis ordinary_analysis(ordinary_syntax);
        if(ordinary) {
            if(!invocation.module_query_facts.empty())ordinary_analysis.observe_queries(graph);
            analyzer.observe_ordinary_module(ordinary_analysis);
        }
        std::vector<sema::NativeModuleImportBinding> module_bindings;
        std::vector<sema::NativeModuleImportCall> module_calls;
		try
		{
            if(importer) {
                auto& plan=*module_import_result;
                analyzer.analyze(unit.tree(),&plan.specs,&module_bindings,&module_calls);
                plan.semantic=sema::CheckNativeModuleImport(module_bindings,module_calls,graph,options.cxx_edition);
                if(!plan.semantic.accepted()||plan.semantic.typed_bindings!=plan.records) {
                    for(const auto& finding:plan.semantic.findings) {
                        std::cerr<<"ERROR: "<<unit.describe(finding.location,finding.message.c_str())<<'\n';
                        record_native_diagnostic(invocation,"semantic",finding.message,&unit.positions(),finding.location);
                    }
                    return false;
                }
                if(group)for(const auto& binding:module_bindings)
                    imported_entities.insert(static_cast<const sema::FunctionEntity*>(binding.binding->entity));
            } else if(prepared) {
                auto list=unit.tree().declarations;
                const auto consumed=prepared->declarations;
                if(!consumed || consumed>list.size)throw InvocationError("invalid header continuation");
                analyzer.finish_suffix({list.data+consumed,list.size-consumed});
            } else analyzer.analyze(unit.tree());
            if(phases)analyzer.observe_instantiations(nullptr);
            semantic_phase.finish();
            if(ordinary) {
                std::string error;
                if(!ordinary->check(ordinary_analysis.interfaces,error)) {
                    std::cerr<<"ERROR: "<<error<<'\n';
                    record_native_diagnostic(invocation,"semantic",error);return false;
                }
                if(!invocation.module_query_facts.empty()) {
                    std::ofstream queries(invocation.module_query_facts,std::ios::binary);
                    ordinary_analysis.write_queries(queries,unit.tree(),ordinary->edition,ordinary->exceptions);
                    queries.close();
                    if(!queries)throw InvocationError("cannot stage ordinary module query facts");
                }
            }
            if(program_unit&&program_unit->provider&&group->source_groups) {
                auto& own=*invocation.ownership;
                for(const auto& entry:provider_document.declarations) {
                    const auto* f=sema::NativeModuleSupportDeclaration(entry,graph);
                    if(!f)continue;
                    std::string name;sema::NativeStrictSummarySet::Signature sig;
                    sema::NativeStrictSummarySet::external_name(*f,graph,name);
                    const auto found=own.external.find(name);
                    const auto* prior=found==own.external.end()?nullptr:&own.functions[found->second];
                    if(!prior||prior->unit>=own.units||prior->unit>=group->units.size()||
                       !group->units[prior->unit].support||group->units[prior->unit].package!=program_unit->package||
                       !sema::NativeStrictSummarySet::signature(*f,sig)||sig!=prior->signature||
                       !support_entities.insert(f).second||!imported_entities.insert(f).second) {
                        const auto* why="Strict module provider support declaration has no matching prior same-package definition";
                        std::cerr<<"ERROR: "<<unit.describe(entry.declaration->location,why)<<'\n';return false;
                    }
                }
            }
            if(invocation.typed_facts_result) {
                std::vector<sema::NativeTypedImport> imports;
                std::vector<sema::NativeTypedImportOrigin> origins;
                if(importer) {
                    auto& plan=*module_import_result;
                    std::unordered_map<const NativeModuleBmiRecord*,std::string> modules;
                    for(const auto& m:plan.modules) {
                        imports.push_back({m.name,m.path});
                        for(const auto& r:m.metadata().exports)modules.emplace(&r,m.name);
                    }
                    for(const auto& b:module_bindings) {
                        const auto it=modules.find(b.record);
                        if(it!=modules.end()&&b.binding&&b.binding->entity)
                            origins.push_back({b.binding->entity,it->second});
                    }
                }
                auto& facts=*invocation.typed_facts_result;
                if(!facts.collect(unit,path,options.cxx_edition,invocation.native_strict,imports,origins,&graph)) {
                    std::cerr<<"ERROR: "<<facts.error<<'\n';record_native_diagnostic(invocation,"semantic",facts.error);
                    return false;
                }
            }
            sema::NativeAllocationSourceIdentity provisional_source;
            std::vector<const sema::FunctionEntity*> checked_functions,checked_static_members;
            const sema::VariableEntity* borrowed_table=nullptr;
            const sema::FunctionEntity* borrowed_lookup=nullptr;
            std::vector<const sema::FunctionEntity*> unused_terminators;
            std::vector<const sema::FunctionEntity*> dormant_view_methods;
            std::vector<const sema::FunctionEntity*> dormant_decimal_methods;
            std::vector<const sema::FunctionEntity*> inline_owners;
            std::vector<const sema::FunctionEntity*> dormant_predicates;
            std::vector<const sema::FunctionEntity*> dormant_searches;
            std::vector<const sema::FunctionEntity*> dormant_text_fold;
            std::vector<const sema::FunctionEntity*> dormant_scalar;
            std::vector<const sema::FunctionEntity*> dormant_strings,dormant_adapters;
            std::vector<const sema::VariableEntity*> dormant_string_limits;
            std::vector<const sema::FunctionEntity*> dormant_floats;
            std::vector<const sema::FunctionEntity*> dormant_exceptions,dormant_unique,dormant_shared;
            const sema::FunctionEntity *dormant_throw=nullptr,*throw_ctor=nullptr;
            std::vector<const sema::FunctionEntity*> dormant_counts;
            const sema::VariableEntity* dormant_count_limit=nullptr;
            std::vector<const sema::FunctionEntity*> dormant_text,dormant_text_callees,dormant_text_bridges,dormant_text_relays;
            std::vector<const sema::VariableEntity*> dormant_text_tables;
            std::vector<const sema::FunctionEntity*> dormant_selectors;
            std::vector<sema::NativeStrictCallEdge> static_member_calls,pair_calls;
            std::vector<const sema::FunctionEntity*> checked_pair_functions;
            sema::NativeStrictIntegralPlan integral_plan;
            sema::NativeStrictBytePlan byte_plan;
            sema::NativeParserSource parser_plan;
            sema::NativeParserForwardSource forwarding;
            std::optional<StrictParserSource> parser_source;
            std::unordered_map<const sema::FunctionEntity*,std::string> provider_export_entities;
            std::vector<sema::NativeStrictObjectIdentity> checked_objects;
            std::vector<sema::NativeStrictTlsIdentity> checked_tls;
            std::vector<const sema::VariableEntity*> value_only_constants;
            std::vector<const sema::VariableEntity*> inline_tags;
            std::vector<const sema::VariableEntity*> boolean_members;
            std::vector<sema::NativeStrictScopeResult::OrderingValue> ordering_values;
            std::vector<const sema::FunctionEntity*> constant_object_bodies;
            std::vector<const sema::VariableEntity*> unmaterialized_constants;
            std::vector<sema::NativeStrictMutableReferenceIdentity> mutable_references;
            std::vector<sema::NativeStrictMutableBoolParameter> mutable_bool_parameters;
            std::vector<sema::NativeStrictMutableBoolCall> mutable_bool_calls;
            std::vector<sema::NativeStrictEnumParameter> enum_parameters;
            std::vector<sema::NativeStrictArrayViewParameter> array_view_parameters;
            std::vector<sema::NativeStrictArrayViewCall> array_view_calls;
            std::vector<sema::NativeStrictArrayViewRead> array_view_reads;
            std::vector<const sema::FunctionEntity*> arithmetic_functions;
            std::unordered_set<const sema::VariableEntity*> selected_loan_slots;
            std::vector<sema::NativeStrictIntegerCandidate> integer_candidates;
            std::unordered_set<const syntax::Expr*> selected_integer_candidates;
            std::vector<sema::NativeStrictCallEdge> ownership_edges;
            std::optional<sema::NativeStrictUnexpectedPlan> unexpected_plan;
            std::optional<sema::NativeExpectedProjectionPlan> expected_projection;
            std::optional<sema::NativeExpectedProviderPlan> expected_provider;
            sema::NativeExpectedLayoutSource expected_layout;
            std::optional<sema::NativeStrictExpectedProviderSource> expected_provider_probe;
            cxc::gpu_compile::NativeProgramUnitSites expected_provider_probe_sites;
            // A real ordinary Native optimization only for the exact
            // observed local shape. No instrumentation-dependent codegen,
            // no Strict scope bypass. Unrelated units skip this pass.
            if(!strict&&!importer&&!program_unit&&!invocation.syntax_only&&
               lowering.object_mode()&&!lowering.host_objects()&&
               options.language==SourceLanguage::Cxx&&options.cxx_freestanding&&
               invocation.c_environment==CEnvironment::Freestanding&&
               !invocation.native_sdk.root.empty()&&invocation.native_sdk.freestanding_headers_selected&&
               options.target==target_model::Target::Linux&&
               target_model::describe(options.target).architecture==target_model::Architecture::X86_64&&
               sema::MayObserveUnexpectedLocalSource(unit.tree(),graph)) {
                auto local=sema::CheckNativeStrictScope(unit.tree(),unit.builtin_begin(),unit.builtin_end(),
                    graph,options.cxx_edition,analyzer);
                if(local.unexpected_source_enrollments==1&&local.unexpected_local_plans.size()==1)
                    unexpected_plan=local.unexpected_local_plans[0];
            }
            // Ordinary selected route only. No Strict enrollment claim or
            // instrumentation-dependent behavior; still use actual calls
            // and normal cleanup, including the external result provider.
            if(!strict&&!unexpected_plan&&!importer&&!program_unit&&!invocation.syntax_only&&
               lowering.object_mode()&&!lowering.host_objects()&&
               options.language==SourceLanguage::Cxx&&options.cxx_freestanding&&
               invocation.c_environment==CEnvironment::Freestanding&&
               !invocation.native_sdk.root.empty()&&invocation.native_sdk.freestanding_headers_selected&&
               options.target==target_model::Target::Linux&&
               target_model::describe(options.target).architecture==target_model::Architecture::X86_64&&
               !graph.expected_primary_constraint_observations.rows().empty()) {
                sema::NativeExpectedProjectionPlan exact;
                sema::NativeExpectedProjectionDiagnostic diagnostic;
                auto& observed=lowering.counters();
                const auto actual_layout=[&](const sema::Type* type,uint64_t& size,uint64_t& alignment) {
                    ++observed.expected_projection_layout_requests;
                    const bool ok=analyzer.object_layout(type,size,alignment);
                    if(ok)++observed.expected_projection_layout_successes;
                    return ok;
                };
                const bool planned=sema::BuildNativeExpectedProjectionPlan(unit.tree(),graph,unit.builtin_begin(),unit.builtin_end(),exact,diagnostic,actual_layout);
                if(planned)expected_projection=exact;
                ++observed.expected_projection_attempts;
                // The first actual rejected plan alone is a sparse diagnostic,
                // not a sum of unrelated graph identities or layout values.
                if(!planned&&!observed.expected_projection_reason) {
                    observed.expected_projection_reason=uint32_t(diagnostic.reason);
                    observed.expected_projection_rows=diagnostic.rows;
                    observed.expected_projection_verified=diagnostic.verified;
                    observed.expected_projection_row=diagnostic.row;
                    observed.expected_projection_layout_present=diagnostic.layout_present;
                    observed.expected_projection_layout_complete=diagnostic.layout_complete;
                    observed.expected_projection_layout_state=diagnostic.layout_state;
                    observed.expected_projection_layout_known=diagnostic.layout_known;
                    observed.expected_projection_size=diagnostic.size;
                    observed.expected_projection_align=diagnostic.align;
                    observed.expected_projection_field_known=diagnostic.field_known;
                    observed.expected_projection_field_ordinal=diagnostic.field_ordinal;
                    observed.expected_projection_field_offset_bits=diagnostic.field_offset_bits;
                }
            }
            // Exact separate ordinary provider plan; genuine selected
            // CTAD evidence is the cheap gate. No Strict or alternate
            // exception/ABI route is admitted by this per-site transfer.
            if(!strict&&!unexpected_plan&&!expected_projection&&!importer&&!program_unit&&!invocation.syntax_only&&
               lowering.object_mode()&&!lowering.host_objects()&&!lowering.exceptions()&&
               options.language==SourceLanguage::Cxx&&options.cxx_freestanding&&
               invocation.c_environment==CEnvironment::Freestanding&&
               !invocation.native_sdk.root.empty()&&invocation.native_sdk.freestanding_headers_selected&&
               options.target==target_model::Target::Linux&&
               target_model::describe(options.target).architecture==target_model::Architecture::X86_64&&
               graph.unexpected_guide_observations.selection_count()) {
                sema::NativeExpectedProviderPlan exact;
                if(sema::BuildNativeExpectedProviderPlan(unit.tree(),graph,unit.builtin_begin(),unit.builtin_end(),exact)) {
                    expected_provider=exact;
                    if(program_sites&&!strict)
                        expected_layout=sema::ObserveNativeExpectedProviderLayout(unit.tree(),graph,exact);
                }
            }
            if (strict) {
                // Check all physically selected headers, even if their
                // declarations become inactive, before publishing sidecars.
                for (const auto& header : unit.dependency_headers(true)) {
                    if(!invocation.native_sdk.root.empty() && std::any_of(invocation.native_sdk.header_inputs.begin(),
                       invocation.native_sdk.header_inputs.end(),[&](const auto& installed){return installed.path==header;}))
                        ++strict->sdk_header_inputs;
                    if ((!invocation.safety_report_output.empty() &&
                        cxc::gpu_compile::same_compile_facts_path(header, invocation.safety_report_output)) ||
                        (!invocation.syntax_only && cxc::gpu_compile::same_compile_facts_path(
                            header,default_output_name(invocation,input))) ||
                        (!invocation.compile_facts_output.empty() &&
                         cxc::gpu_compile::same_compile_facts_path(header,invocation.compile_facts_output)) ||
                        (invocation.dependencies.mode == MakeDependencies::Mode::SideFile &&
                         cxc::gpu_compile::same_compile_facts_path(header,side_dependencies_path(invocation,path))))
                        throw InvocationError("Native Strict output is the same as a selected header");
                }
                sema::NativeStrictGroupedDeclarationObservation grouped_declarations;
                sema::NativeStrictGroupedCandidateSource candidate_source;
                const bool grouped_declaration_scope=invocation.strict_program&&invocation.ownership&&
                    !invocation.module_program&&invocation.inputs.size()==2&&!invocation.provisional_runtime&&
                    !importer&&!program_unit&&!invocation.syntax_only&&lowering.object_mode()&&!lowering.host_objects()&&
                    options.language==SourceLanguage::Cxx&&options.cxx_freestanding&&
                    invocation.c_environment==CEnvironment::Freestanding&&!invocation.native_sdk.root.empty()&&
                    invocation.native_sdk.freestanding_headers_selected&&options.target==target_model::Target::Linux&&
                    target_model::describe(options.target).architecture==target_model::Architecture::X86_64;
                auto result = grouped_declaration_scope?
                    sema::CheckNativeStrictGroupedDeclarations(unit.tree(),unit.builtin_begin(),unit.builtin_end(),
                        graph,options.cxx_edition,analyzer,*invocation.ownership,grouped_declarations,
                        expected_collection&&expected_collection->candidate_eligible&&!options.modes.exceptions?&candidate_source:nullptr):
                    sema::CheckNativeStrictScope(unit.tree(), unit.builtin_begin(), unit.builtin_end(), graph, options.cxx_edition, analyzer, invocation.ownership,
                        invocation.provisional_runtime?&invocation.provisional_role:nullptr,true,invocation.parser_import!=nullptr);
                strict->grouped_expected_provider_declaration_witnesses+=grouped_declarations.provider_witnesses;
                strict->grouped_expected_caller_declaration_witnesses+=grouped_declarations.caller_witnesses;
                strict->grouped_expected_enum_declarations+=grouped_declarations.enum_declarations;
                strict->grouped_expected_enum_enumerators+=grouped_declarations.enumerators;
                strict->grouped_expected_record_declarations+=grouped_declarations.record_declarations;
                strict->grouped_expected_record_fields+=grouped_declarations.record_fields;
                strict->grouped_expected_record_bytes+=grouped_declarations.record_bytes;
                strict->grouped_independent_record_declarations+=grouped_declarations.independent_records;
                strict->grouped_independent_record_fields+=grouped_declarations.independent_fields;
                strict->grouped_independent_record_bytes+=grouped_declarations.independent_bytes;
                strict->grouped_inert_template_declarations+=grouped_declarations.inert_templates;
                strict->grouped_inert_alias_declarations+=grouped_declarations.inert_aliases;
                strict->grouped_expected_provider_storage_declarations+=grouped_declarations.provider_storage_declarations;
                strict->grouped_expected_provider_storage_members+=grouped_declarations.provider_storage_members;
                strict->grouped_expected_provider_unexpected_primaries+=grouped_declarations.provider_unexpected_primaries;
                strict->grouped_expected_provider_unexpected_guides+=grouped_declarations.provider_unexpected_guides;
                strict->grouped_expected_provider_unexpected_selections+=grouped_declarations.provider_unexpected_selections;
                strict->grouped_expected_provider_primary_declarations+=grouped_declarations.provider_primary_declarations;
                strict->grouped_expected_provider_primary_constraints+=grouped_declarations.provider_primary_constraints;
                strict->grouped_expected_provider_void_forward_observed+=grouped_declarations.provider_void_forward_observed;
                strict->grouped_expected_provider_void_forward_declarations+=grouped_declarations.provider_void_forward_declarations;
                strict->grouped_expected_provider_declaration_aliases+=grouped_declarations.provider_declaration_aliases;
                strict->grouped_expected_provider_alias_prototypes+=grouped_declarations.provider_alias_prototypes;
                strict->grouped_expected_provider_identity_assertions+=grouped_declarations.provider_identity_assertions;
                strict->grouped_expected_provider_layout_objects+=grouped_declarations.provider_layout_objects;
                strict->grouped_expected_provider_layout_queries+=grouped_declarations.provider_layout_queries;
                strict->grouped_expected_caller_storage_declarations+=grouped_declarations.caller_storage_declarations;
                strict->grouped_expected_caller_storage_members+=grouped_declarations.caller_storage_members;
                strict->grouped_expected_caller_unexpected_primaries+=grouped_declarations.caller_unexpected_primaries;
                strict->grouped_expected_caller_unexpected_guides+=grouped_declarations.caller_unexpected_guides;
                strict->grouped_expected_caller_unexpected_selections+=grouped_declarations.caller_unexpected_selections;
                strict->grouped_expected_caller_primary_declarations+=grouped_declarations.caller_primary_declarations;
                strict->grouped_expected_caller_primary_constraints+=grouped_declarations.caller_primary_constraints;
                strict->grouped_expected_caller_void_forward_observed+=grouped_declarations.caller_void_forward_observed;
                strict->grouped_expected_caller_void_forward_declarations+=grouped_declarations.caller_void_forward_declarations;
                strict->grouped_expected_caller_declaration_aliases+=grouped_declarations.caller_declaration_aliases;
                strict->grouped_expected_caller_alias_prototypes+=grouped_declarations.caller_alias_prototypes;
                const auto& caller_source=grouped_declarations.caller_source;
                if(caller_source.status!=sema::NativeStrictGroupedSourceStatus::NotApplicable) {
                    if(strict->grouped_expected_caller_source_status!="not-applicable")
                        throw InvocationError("duplicate grouped expected caller source role");
                    strict->grouped_expected_caller_source_status=
                        caller_source.status==sema::NativeStrictGroupedSourceStatus::VerifiedPending?"verified-pending":"refused";
                    strict->grouped_expected_caller_source_failure=caller_source.failure?caller_source.failure:"";
                    strict->grouped_expected_caller_source_demand_observed=caller_source.demand_observed;
                    strict->grouped_expected_caller_source_definitions=caller_source.definitions;
                    strict->grouped_expected_caller_source_roles=caller_source.roles;
                    strict->grouped_expected_caller_source_external_providers=caller_source.external_providers;
                    strict->grouped_expected_caller_source_root_demands=caller_source.root_demands;
                    strict->grouped_expected_caller_source_member_demands=caller_source.member_demands;
                    strict->grouped_expected_caller_source_distinct_demands=caller_source.distinct_demands;
                    strict->grouped_expected_caller_source_lists=caller_source.lists;
                    strict->grouped_expected_caller_source_guard_trap_edges=caller_source.guard_trap_edges;
                    strict->grouped_expected_caller_source_functions=caller_source.functions;
                    strict->grouped_expected_caller_source_owners=caller_source.owners;
                    strict->grouped_expected_caller_source_guards=caller_source.guards;
                    strict->grouped_expected_caller_source_reads=caller_source.reads;
                    strict->grouped_expected_caller_source_returns=caller_source.returns;
                    strict->grouped_expected_caller_source_pending_rows=caller_source.pending_rows;
                }
                const auto& provider_source=grouped_declarations.provider_source;
                if(provider_source.status!=sema::NativeStrictGroupedSourceStatus::NotApplicable) {
                    if(strict->grouped_expected_provider_source_status!="not-applicable") {
                        if(!expected_collection||!expected_collection->caller_attempted)
                            throw InvocationError("duplicate grouped expected provider source role");
                        result.findings.push_back({"CXN0001","second grouped expected diagnostic source has provider role, not caller",kNoLocation,true});
                    }else {
                        strict->grouped_expected_provider_source_status=
                            provider_source.status==sema::NativeStrictGroupedSourceStatus::VerifiedPending?
                            "verified-pending":"refused";
                        strict->grouped_expected_provider_source_failure=provider_source.failure?provider_source.failure:"";
                        strict->grouped_expected_provider_source_demand_observed=provider_source.demand_observed;
                        strict->grouped_expected_provider_source_definitions=provider_source.definitions;
                        strict->grouped_expected_provider_source_roles=provider_source.roles;
                        strict->grouped_expected_provider_source_external_providers=provider_source.external_providers;
                        strict->grouped_expected_provider_source_root_demands=provider_source.root_demands;
                        strict->grouped_expected_provider_source_member_demands=provider_source.member_demands;
                        strict->grouped_expected_provider_source_distinct_demands=provider_source.distinct_demands;
                        strict->grouped_expected_provider_source_lists=provider_source.lists;
                        strict->grouped_expected_provider_source_guard_trap_edges=provider_source.guard_trap_edges;
                        strict->grouped_expected_provider_source_functions=provider_source.functions;
                        strict->grouped_expected_provider_source_returns=provider_source.returns;
                        strict->grouped_expected_provider_source_errors=provider_source.errors;
                        strict->grouped_expected_provider_source_values=provider_source.values;
                        strict->grouped_expected_provider_source_pending_rows=provider_source.pending_rows;
                    }
                }
                if(!invocation.ownership&&!invocation.provisional_runtime&&!importer&&!program_unit&&
                   !invocation.syntax_only&&lowering.object_mode()&&!lowering.host_objects()&&
                   options.language==SourceLanguage::Cxx&&options.cxx_freestanding&&
                   invocation.c_environment==CEnvironment::Freestanding&&
                   !invocation.native_sdk.root.empty()&&invocation.native_sdk.freestanding_headers_selected&&
                   options.target==target_model::Target::Linux&&
                   target_model::describe(options.target).architecture==target_model::Architecture::X86_64&&
                   sema::MayObserveUnexpectedLocalSource(unit.tree(),graph)&&
                   result.unexpected_source_enrollments==1&&result.unexpected_local_plans.size()==1) {
                    // The first pass only observes; the fresh second pass
                    // independently checks every declaration and body.
                    const auto exact=result.unexpected_local_plans[0];
                    result=sema::CheckNativeStrictUnexpectedSourceRules(unit.tree(),unit.builtin_begin(),unit.builtin_end(),
                        graph,options.cxx_edition,analyzer,exact,true);
                    if(result.unexpected_lowir_pending) {
                        if(strict->unexpected_lowir_pending||!result.findings.empty()||
                           result.unexpected_local_plans.size()!=1||!(result.unexpected_local_plans[0]==exact))
                            throw InvocationError("unexpected local witness lacks unique reconciled source plan");
                        strict->unexpected_lowir_pending=true;
                        unexpected_plan=exact;
                        // This owner is not a generic wide record: only
                        // its actual private-parent leaves will be mapped.
                        result.checked_objects.push_back({exact.function,exact.destination});
                    }
                }
                // Exact single-unit diagnostic path, no output or final
                // admission. Fresh typed source pass independently creates
                // pending obligations; no filtering of original findings.
                if(!unexpected_plan&&!invocation.ownership&&!invocation.provisional_runtime&&!importer&&!program_unit&&
                   !program_sites&&!invocation.syntax_only&&invocation.compile_only&&invocation.inputs.size()==1&&
                   !invocation.whole_source_lto&&invocation.optimizer.level==0&&lowering.object_mode()&&
                   !lowering.host_objects()&&!lowering.exceptions()&&
                   invocation.dependencies.mode==MakeDependencies::Mode::None&&invocation.typed_facts_output.empty()&&
                   invocation.compile_facts_output.empty()&&invocation.diagnostic_facts_output.empty()&&
                   invocation.dependency_facts_output.empty()&&options.language==SourceLanguage::Cxx&&options.cxx_freestanding&&
                   invocation.c_environment==CEnvironment::Freestanding&&!invocation.native_sdk.root.empty()&&
                   invocation.native_sdk.freestanding_headers_selected&&options.target==target_model::Target::Linux&&
                   target_model::describe(options.target).architecture==target_model::Architecture::X86_64&&
                   result.expected_provider_source.layout&&result.expected_source_pending==3&&result.findings.size()==4) {
                    const auto exact=result.expected_provider_source;
                    result=sema::CheckNativeStrictExpectedProviderSourceRules(unit.tree(),unit.builtin_begin(),
                        unit.builtin_end(),graph,options.cxx_edition,analyzer,exact);
                    if(result.expected_provider_lowir_pending) {
                        if(!result.findings.empty()||!(result.expected_provider_source==exact)||
                           strict->expected_provider_preopt_pending)
                            throw InvocationError("expected provider preopt source identity differs");
                        strict->expected_provider_preopt_pending=true;
                        expected_provider_probe=exact;expected_provider=exact.plan;
                    }
                }
                if(invocation.provisional_runtime) {
                    provisional_source=result.provisional_allocation;
                    strict->provisional_role_declarations=result.provisional_allocation_role_declarations;
                    if(provisional_source.private_cell)selected_loan_slots.insert(provisional_source.private_cell);
                }
                if(program_unit&&program_unit->support) {
                    if(result.checked_functions.empty()) {
                        std::cerr<<"ERROR: Strict module support requires actual checked scalar definitions\n";return false;
                    }
                    for(const auto* f:result.checked_functions) {
                        std::string name;sema::NativeStrictSummarySet::Signature sig;
                        if(!f||!sema::NativeStrictSummarySet::external_name(*f,graph,name)||name=="main"||
                           native::runtime_provides(name.c_str())||
                           !sema::NativeStrictSummarySet::signature(*f,sig)||sig.result>3||
                           std::any_of(sig.parameters.begin(),sig.parameters.end(),[](uint8_t tag){return !tag||tag>3;})) {
                            std::cerr<<"ERROR: Strict module support requires direct C-linkage scalar definitions\n";return false;
                        }
                    }
                }
                if(provider) {
                    const auto module=sema::CheckNativeModuleProvider(provider_document,unit.tree(),graph,result,
                        unit.builtin_begin(),unit.builtin_end(),program_unit&&!program_unit->imports.empty(),
                        program_unit&&group->source_groups?&support_entities:nullptr);
                    if(!module.accepted()) {
                        for(const auto& finding:module.findings)
                            std::cerr<<"ERROR: "<<unit.describe(finding.location,finding.message.c_str())<<'\n';
                        return false;
                    }
                    auto& bmi=*module_result;
                    bmi.module=module.module;bmi.edition=options.cxx_edition;
                    bmi.typed_declarations=static_cast<uint32_t>(module.declarations_checked-module.support_declarations);
                    if(program_unit&&group->source_groups) {
                        program_unit->support_bindings=module.support_declarations;
                        group->support_bindings+=module.support_declarations;
                    }
                    bmi.private_functions=static_cast<uint32_t>(module.private_functions.size());
                    for(const auto& e:module.exports) {
                        NativeModuleBmiRecord record;
                        record.name=e.name;record.symbol=e.symbol;
                        if(!provider_export_entities.emplace(e.entity,e.symbol).second)
                            throw InvocationError("duplicate native module provider typed export identity");
                        record.result=static_cast<uint8_t>(e.result);
                        for(auto t:e.parameters)record.parameters.push_back(static_cast<uint8_t>(t));
                        record.is_noexcept=e.is_noexcept;
                        record.file=unit.positions().file_of(e.location);
                        record.line=unit.positions().line_of(e.location);
                        record.column=unit.positions().column_of(e.location);
                        bmi.exports.push_back(std::move(record));
                    }
                }
                if(result.empty_translation_unit) {
                    if(!invocation.native_strict || !invocation.compile_only || invocation.syntax_only ||
                       invocation.strict_program || invocation.provisional_runtime || invocation.ownership ||
                       invocation.ordinary_module || program_unit || importer || provider ||
                       invocation.inputs.size()!=1 || !lowering.object_mode() || lowering.host_objects() ||
                       !options.cxx_freestanding || options.cxx_edition!=29 ||
                       invocation.native_sdk.root.empty() || options.target!=target_model::Target::Linux ||
                       options.language!=SourceLanguage::Cxx || invocation.optimizer.level!=0)
                        result.findings.push_back({"CXN0001","no checked native scalar definitions",UINT32_MAX,true});
                    else strict->empty_translation_unit=true;
                }
                strict->source_functions_checked += result.functions;
                strict->cxx_edition = options.cxx_edition;
                strict->edition_feature_checks += result.edition_feature_checks;
                strict->loop_proof_checks += result.loop_proof_checks;
                strict->control_transfer_checks += result.control_transfer_checks;
                strict->wide_record_layout_checks+=result.wide_record_layout_checks;
                strict->wide_record_lifetime_checks+=result.wide_record_lifetime_checks;
                strict->wide_record_enum_fields+=result.wide_record_enum_fields;
                strict->wide_record_u64_fields+=result.wide_record_u64_fields;
                strict->wide_record_reads+=result.wide_record_reads;
                strict->wide_record_writes+=result.wide_record_writes;
                strict->object_layout_checks += result.object_layout_checks;
                strict->mixed_union_pattern_checks+=result.mixed_union_pattern_checks;
                strict->mixed_union_concrete_checks+=result.mixed_union_concrete_checks;
                strict->mixed_union_lifetime_checks+=result.mixed_union_lifetime_checks;
                strict->mixed_union_reads+=result.mixed_union_reads;
                strict->mixed_union_value_lifetimes+=result.mixed_union_value_lifetimes;
                strict->mixed_union_error_lifetimes+=result.mixed_union_error_lifetimes;
                strict->object_lifetime_checks += result.object_lifetime_checks;
                strict->member_access_checks += result.member_access_checks;
                strict->object_call_checks += result.object_call_checks;
                strict->union_layout_checks += result.union_layout_checks;
                strict->union_lifetime_checks += result.union_lifetime_checks;
                strict->union_read_checks += result.union_read_checks;
                strict->union_write_checks += result.union_write_checks;
                strict->union_merge_checks += result.union_merge_checks;
                strict->array_alias_checks += result.array_alias_checks;
                strict->array_layout_checks += result.array_layout_checks;
                strict->array_lifetime_checks += result.array_lifetime_checks;
                strict->array_bounds_checks += result.array_bounds_checks;
                strict->array_read_checks += result.array_read_checks;
                strict->array_write_checks += result.array_write_checks;
                strict->byte_read_checks += result.byte_read_checks;
                strict->byte_write_checks += result.byte_write_checks;
                strict->wide_comparisons+=result.wide_comparisons;strict->wide_subtractions+=result.wide_subtractions;
                strict->wide_narrowings+=result.wide_narrowings;strict->wide_additions+=result.wide_additions;
                strict->inert_record_declaration_checks+=result.inert_record_declaration_checks;
                strict->inert_record_field_checks+=result.inert_record_field_checks;
                strict->inert_record_bytes+=result.inert_record_bytes;
                strict->inert_record_embedded_fields+=result.inert_record_embedded_fields;
                strict->inert_record_embedded_bytes+=result.inert_record_embedded_bytes;
                strict->inert_record_demand_checks+=result.inert_record_demand_checks;
                strict->inert_value_primary_checks+=result.inert_value_primary_checks;
                strict->inert_value_alias_template_checks+=result.inert_value_alias_template_checks;
                strict->inert_boolean_value_alias_checks+=result.inert_boolean_value_alias_checks;
                strict->inert_value_demand_checks+=result.inert_value_demand_checks;
                strict->type_only_void_pack_alias_checks+=result.type_only_void_pack_alias_checks;
                strict->type_only_forward_alias_checks+=result.type_only_forward_alias_checks;
                strict->numeric_trait_classes+=result.numeric_trait_classes;
                strict->numeric_trait_values+=result.numeric_trait_values;
                strict->numeric_trait_functions+=result.numeric_trait_functions;
                strict->type_only_template_checks+=result.type_only_template_checks;
                strict->type_only_template_alias_checks+=result.type_only_template_alias_checks;
                strict->type_only_selector_empty_primary_checks+=result.type_only_selector_empty_primary_checks;
                strict->same_type_primary_checks+=result.same_type_primary_checks;
                strict->same_type_partial_checks+=result.same_type_partial_checks;
                strict->same_type_concrete_checks+=result.same_type_concrete_checks;
                strict->same_type_value_checks+=result.same_type_value_checks;
                strict->cv_composition_pattern_checks+=result.cv_composition_pattern_checks;
                strict->cv_composition_forward_checks+=result.cv_composition_forward_checks;
                strict->cv_composition_concrete_checks+=result.cv_composition_concrete_checks;
                strict->cv_composition_result_checks+=result.cv_composition_result_checks;
                strict->unary_type_primary_checks+=result.unary_type_primary_checks;
                strict->unary_type_partial_checks+=result.unary_type_partial_checks;
                strict->unary_type_concrete_checks+=result.unary_type_concrete_checks;
                strict->unary_type_value_checks+=result.unary_type_value_checks;
                strict->unary_const_checks+=result.unary_const_checks;
                strict->unary_lvalue_checks+=result.unary_lvalue_checks;
                strict->unary_rvalue_checks+=result.unary_rvalue_checks;
                strict->unary_pointer_checks+=result.unary_pointer_checks;
                strict->pointer_delegate_pattern_checks+=result.pointer_delegate_pattern_checks;
                strict->pointer_delegate_concrete_checks+=result.pointer_delegate_concrete_checks;
                strict->pointer_delegate_cv_checks+=result.pointer_delegate_cv_checks;
                strict->pointer_delegate_impl_checks+=result.pointer_delegate_impl_checks;
                strict->pointer_delegate_value_checks+=result.pointer_delegate_value_checks;
                strict->remove_pointer_pattern_checks+=result.remove_pointer_pattern_checks;
                strict->remove_pointer_forward_checks+=result.remove_pointer_forward_checks;
                strict->remove_pointer_concrete_checks+=result.remove_pointer_concrete_checks;
                strict->remove_pointer_cv_checks+=result.remove_pointer_cv_checks;
                strict->remove_pointer_predicate_checks+=result.remove_pointer_predicate_checks;
                strict->remove_pointer_impl_checks+=result.remove_pointer_impl_checks;
                strict->remove_pointer_selector_checks+=result.remove_pointer_selector_checks;
                strict->remove_pointer_result_checks+=result.remove_pointer_result_checks;
                strict->trivial_copy_pattern_checks+=result.trivial_copy_pattern_checks;
                strict->trivial_copy_concrete_checks+=result.trivial_copy_concrete_checks;
                strict->trivial_copy_fold_checks+=result.trivial_copy_fold_checks;
                strict->trivial_copy_value_checks+=result.trivial_copy_value_checks;
                strict->trivial_copy_forward_pattern_checks+=result.trivial_copy_forward_pattern_checks;
                strict->trivial_copy_forward_value_checks+=result.trivial_copy_forward_value_checks;
                strict->trivial_copy_forward_fold_checks+=result.trivial_copy_forward_fold_checks;
                strict->trivial_copy_forward_member_checks+=result.trivial_copy_forward_member_checks;
                strict->expected_alternative_pattern_checks+=result.expected_alternative_pattern_checks;
                strict->expected_alternative_concrete_checks+=result.expected_alternative_concrete_checks;
                strict->expected_alternative_assert_checks+=result.expected_alternative_assert_checks;
                strict->expected_alternative_value_checks+=result.expected_alternative_value_checks;
                strict->expected_alternative_assert_demands+=result.expected_alternative_assert_demands;
                strict->expected_alternative_value_demands+=result.expected_alternative_value_demands;
                strict->expected_alternative_assert_consumed+=result.expected_alternative_assert_consumed;
                strict->expected_alternative_value_consumed+=result.expected_alternative_value_consumed;
                strict->expected_primary_constraint_observations+=result.expected_primary_constraint_observations;
                strict->expected_primary_constraint_value_sites+=result.expected_primary_constraint_value_sites;
                strict->expected_primary_constraint_error_sites+=result.expected_primary_constraint_error_sites;
                strict->expected_primary_constraint_complete_suffixes+=result.expected_primary_constraint_complete_suffixes;
                strict->expected_primary_constraint_new_demands+=result.expected_primary_constraint_new_demands;
                strict->expected_primary_constraint_new_selected+=result.expected_primary_constraint_new_selected;
                strict->expected_primary_constraint_new_other+=result.expected_primary_constraint_new_other;
                strict->expected_primary_constraint_prior_demands+=result.expected_primary_constraint_prior_demands;
                strict->expected_primary_constraint_prior_storage_reads+=result.expected_primary_constraint_prior_storage_reads;
                strict->expected_primary_constraint_final_demands+=result.expected_primary_constraint_final_demands;
                strict->expected_primary_constraint_final_storage_reads+=result.expected_primary_constraint_final_storage_reads;
                strict->expected_primary_constraint_value_new_selected+=result.expected_primary_constraint_value_new_selected;
                strict->expected_primary_constraint_error_new_selected+=result.expected_primary_constraint_error_new_selected;
                strict->expected_primary_constraint_value_final_demands+=result.expected_primary_constraint_value_final_demands;
                strict->expected_primary_constraint_error_final_demands+=result.expected_primary_constraint_error_final_demands;
                strict->expected_primary_constraint_linked_unexpected_prior+=result.expected_primary_constraint_linked_unexpected_prior;
                strict->expected_primary_constraint_linked_unexpected_error+=result.expected_primary_constraint_linked_unexpected_error;
                strict->expected_primary_constraint_consumed+=result.expected_primary_constraint_consumed;
                strict->expected_primary_constraint_remaining+=result.expected_primary_constraint_remaining;
                strict->expected_primary_constraint_value_consumed+=result.expected_primary_constraint_value_consumed;
                strict->expected_primary_constraint_error_consumed+=result.expected_primary_constraint_error_consumed;
                strict->expected_return_source_rows+=result.expected_return_source_rows;
                strict->expected_return_source_enrollments+=result.expected_return_source_enrollments;
                strict->expected_return_source_errors+=result.expected_return_source_errors;
                strict->expected_return_source_values+=result.expected_return_source_values;
                strict->expected_caller_source_rows+=result.expected_caller_source_rows;
                strict->expected_caller_source_enrollments+=result.expected_caller_source_enrollments;
                strict->expected_caller_source_reads+=result.expected_caller_source_reads;
                strict->expected_source_pending+=result.expected_source_pending;
                strict->expected_provider_unexpected_primaries+=result.expected_provider_unexpected_primaries;
                strict->expected_provider_unexpected_guides+=result.expected_provider_unexpected_guides;
                strict->expected_provider_unexpected_selections+=result.expected_provider_unexpected_selections;
                strict->expected_provider_primary_declarations+=result.expected_provider_primary_declarations;
                strict->expected_provider_primary_constraints+=result.expected_provider_primary_constraints;
                strict->expected_provider_void_forward_observed+=result.expected_provider_void_forward_observed;
                strict->expected_provider_void_forward_declarations+=result.expected_provider_void_forward_declarations;
                strict->expected_provider_declaration_aliases+=result.expected_provider_declaration_aliases;
                strict->expected_provider_alias_prototypes+=result.expected_provider_alias_prototypes;
                strict->expected_provider_identity_assertions+=result.expected_provider_identity_assertions;
                strict->expected_provider_layout_objects+=result.expected_provider_layout_objects;
                strict->expected_provider_layout_queries+=result.expected_provider_layout_queries;
                strict->expected_provider_source_functions+=result.expected_provider_source_functions;
                strict->expected_provider_source_returns+=result.expected_provider_source_returns;
                strict->expected_provider_source_errors+=result.expected_provider_source_errors;
                strict->expected_provider_source_values+=result.expected_provider_source_values;
                strict->unexpected_constraint_observations+=result.unexpected_constraint_observations;
                strict->unexpected_constraint_complete_suffixes+=result.unexpected_constraint_complete_suffixes;
                strict->unexpected_constraint_new_demands+=result.unexpected_constraint_new_demands;
                strict->unexpected_constraint_new_selected+=result.unexpected_constraint_new_selected;
                strict->unexpected_constraint_new_other+=result.unexpected_constraint_new_other;
                strict->unexpected_constraint_prior_demands+=result.unexpected_constraint_prior_demands;
                strict->unexpected_constraint_prior_storage_reads+=result.unexpected_constraint_prior_storage_reads;
                strict->unexpected_constraint_final_demands+=result.unexpected_constraint_final_demands;
                strict->unexpected_constraint_final_storage_reads+=result.unexpected_constraint_final_storage_reads;
                strict->unexpected_constraint_consumed+=result.unexpected_constraint_consumed;
                strict->unexpected_constraint_remaining+=result.unexpected_constraint_remaining;
                strict->unexpected_source_layouts+=result.unexpected_source_layouts;
                strict->unexpected_source_constructors+=result.unexpected_source_constructors;
                strict->unexpected_source_getters+=result.unexpected_source_getters;
                strict->unexpected_source_initialized+=result.unexpected_source_initialized;
                strict->unexpected_source_guides+=result.unexpected_source_guides;
                strict->unexpected_source_destinations+=result.unexpected_source_destinations;
                strict->unexpected_source_reads+=result.unexpected_source_reads;
                strict->unexpected_source_enrollments+=result.unexpected_source_enrollments;
                strict->unexpected_source_guide_declarations+=result.unexpected_source_guide_declarations;
                strict->unexpected_source_guide_selections+=result.unexpected_source_guide_selections;
                strict->unexpected_source_demands+=result.unexpected_source_demands;
                strict->unexpected_source_rule_primaries+=result.unexpected_source_rule_primaries;
                strict->unexpected_source_rule_guides+=result.unexpected_source_rule_guides;
                strict->unexpected_source_rule_aliases+=result.unexpected_source_rule_aliases;
                strict->unexpected_source_rule_owners+=result.unexpected_source_rule_owners;
                strict->unexpected_source_rule_reads+=result.unexpected_source_rule_reads;
                strict->reference_or_pattern_checks+=result.reference_or_pattern_checks;
                strict->reference_or_concrete_checks+=result.reference_or_concrete_checks;
                strict->reference_or_operand_checks+=result.reference_or_operand_checks;
                strict->reference_or_value_checks+=result.reference_or_value_checks;
                strict->type_only_template_partial_checks+=result.type_only_template_partial_checks;
                strict->type_only_template_demand_checks+=result.type_only_template_demand_checks;
                strict->enum_declaration_checks+=result.enum_declaration_checks;
                strict->enum_enumerator_checks+=result.enum_enumerator_checks;
                strict->enum_parameter_checks+=result.enum_parameter_checks;
                strict->enum_argument_checks+=result.enum_argument_checks;
                strict->enum_comparison_checks+=result.enum_comparison_checks;
                strict->wide_range_additions+=result.wide_range_additions;
                strict->wide_signed_comparisons+=result.wide_signed_comparisons;strict->wide_signed_narrowings+=result.wide_signed_narrowings;
                strict->wide_signed_literal_negations+=result.wide_signed_literal_negations;
                checked_objects = std::move(result.checked_objects);
                checked_tls=std::move(result.checked_tls);
                value_only_constants=std::move(result.value_only_constants);
                inline_tags=std::move(result.inline_tags);
                boolean_members=std::move(result.boolean_members);
                ordering_values=std::move(result.ordering_values);
                constant_object_bodies=std::move(result.constant_object_bodies);
                strict->constant_object_bodies+=constant_object_bodies.size();
                unmaterialized_constants=std::move(result.unmaterialized_constants);
                strict->shared_loan_checks+=result.shared_loan_checks;
                strict->exclusive_loan_checks+=result.exclusive_loan_checks;
                strict->lexical_loan_ends+=result.lexical_loan_ends;
                mutable_references=std::move(result.mutable_references);
                mutable_bool_parameters=std::move(result.mutable_bool_parameters);mutable_bool_calls=std::move(result.mutable_bool_calls);
                strict->mutable_bool_parameter_checks+=result.mutable_bool_parameter_checks;
                strict->mutable_bool_argument_checks+=result.mutable_bool_argument_checks;
                strict->mutable_bool_read_checks+=result.mutable_bool_read_checks;
                strict->mutable_bool_write_checks+=result.mutable_bool_write_checks;
                for(const auto& call:mutable_bool_calls)selected_loan_slots.insert(call.owner);
                enum_parameters=std::move(result.enum_parameters);
                array_view_parameters=std::move(result.array_view_parameters);array_view_calls=std::move(result.array_view_calls);
                array_view_reads=std::move(result.array_view_reads);
                strict->array_view_parameter_checks+=result.array_view_parameter_checks;
                strict->array_view_argument_checks+=result.array_view_argument_checks;
                strict->array_view_read_checks+=result.array_view_read_checks;
                arithmetic_functions=std::move(result.arithmetic_functions);
                integer_candidates=std::move(result.integer_candidates);
                for(const auto& c:integer_candidates)selected_integer_candidates.insert(c.expression);
                for(const auto& loan:mutable_references){selected_loan_slots.insert(loan.reference);selected_loan_slots.insert(loan.owner);}
                if(invocation.ownership) {
                    auto& own=*invocation.ownership;
                    ownership_edges=std::move(result.runtime_edges);
                    own.borrow_params+=result.borrow_parameter_checks;
                    own.borrow_args+=result.borrow_argument_checks;
                    own.borrow_forward+=result.borrow_forward_checks;
                    own.borrow_reads+=result.borrow_read_checks;
                }
                // Until successful lowering has established runtime coverage,
                // no checked source body counts as a runtime CFG proof.
                checked_functions = std::move(result.checked_functions);
                dormant_selectors=std::move(result.dormant_selectors);
                strict->selector_functions+=dormant_selectors.size();
                strict->selector_edges+=result.selector_edges;
                strict->selector_calls+=result.selector_calls;
                strict->selector_expressions+=result.selector_expressions;
                strict->selector_initializers+=result.selector_initializers;
                checked_pair_functions=std::move(result.checked_pair_functions);
                integral_plan=std::move(result.integral);
                byte_plan=std::move(result.bytes);
                for(const auto& c:byte_plan.calls)selected_integer_candidates.insert(c.expression);
                for(const auto& c:byte_plan.aggregates)selected_integer_candidates.insert(c.expression);
                for(const auto& c:byte_plan.literals)selected_integer_candidates.insert(c.expression);
                for(const auto& c:integral_plan.calls)selected_integer_candidates.insert(c.expression);
                for(const auto& c:integral_plan.aggregates)selected_integer_candidates.insert(c.expression);
                for(const auto& c:integral_plan.operations)selected_integer_candidates.insert(c.expression);
                parser_plan=std::move(result.parser);
                forwarding=result.parser_forward;
                if(pairs&&(parser_plan.parse||forwarding.forward))
                    pairs->parser.interface=std::move(result.parser_interface);
                if(forwarding.forward||invocation.parser_import) {
                    const auto* contract=invocation.parser_import;
                    if(!pairs||!contract||!contract->entry.observed()||invocation.parser_export||
                       pairs->parser.interface!=contract->interface||!forwarding.forward||!forwarding.target||
                       !forwarding.call||parser_plan.parse||byte_plan.record||integral_plan.record||
                       !checked_pair_functions.empty()||!pair_calls.empty()||invocation.ownership||
                       invocation.strict_program||invocation.provisional_runtime||provider||importer||
                       program_unit||program_sites||expected_collection||strict->empty_translation_unit||
                       !static_member_calls.empty()||!selected_integer_candidates.empty()||
                       !selected_integer_candidates.insert(forwarding.call).second)
                        strict->findings.push_back({"CXN0001","forwarding interface differs from checked definition",path,0,0,true});
                }
                if(parser_plan.parse) {
                    if(!pairs||byte_plan.record||integral_plan.record||!checked_pair_functions.empty()||
                       !pair_calls.empty()||invocation.ownership||invocation.strict_program||invocation.provisional_runtime||
                       provider||importer||program_unit||program_sites||expected_collection||
                       strict->empty_translation_unit||!static_member_calls.empty()||
                       !parser_source.emplace(parser_plan).select(selected_integer_candidates,pairs->parser.table))
                        strict->findings.push_back({"CXN0001","incomplete counted parser source graph",path,0,0,true});
                }
                pair_calls=std::move(result.pair_calls);
                checked_static_members=std::move(result.checked_static_members);
                borrowed_table=result.borrowed_table;
                borrowed_lookup=result.borrowed_lookup;
                strict->borrowed_table_uses+=result.borrowed_table_uses;
                unused_terminators=std::move(result.unused_terminators);
                strict->unused_terminators+=unused_terminators.size();
                dormant_view_methods=std::move(result.dormant_view_methods);
                strict->dormant_view_methods+=dormant_view_methods.size();
                dormant_decimal_methods=std::move(result.dormant_decimal_methods);
                strict->dormant_decimal_methods+=dormant_decimal_methods.size();
                strict->dormant_view_failure_calls+=result.dormant_view_failure_calls;
                inline_owners=std::move(result.inline_owner_functions);
                strict->inline_owner_functions+=inline_owners.size();
                strict->inline_owner_classes+=result.inline_owner_classes;
                strict->inline_owner_calls+=result.inline_owner_calls;
                strict->inline_owner_instances+=result.inline_owner_instances;
                dormant_predicates=std::move(result.dormant_predicates);
                strict->dormant_predicates+=dormant_predicates.size();
                strict->dormant_enum_unions+=result.dormant_enum_unions;
                strict->dormant_enum_points+=result.dormant_enum_points;
                strict->dormant_enum_ranges+=result.dormant_enum_ranges;
                strict->dormant_guarded_reads+=result.dormant_guarded_reads;
                dormant_searches=std::move(result.dormant_searches);
                strict->dormant_search_functions+=dormant_searches.size();
                strict->dormant_search_edges+=result.dormant_search_edges;
                dormant_text_fold=std::move(result.dormant_text_fold);
                strict->dormant_text_fold_functions+=dormant_text_fold.size();
                dormant_scalar=std::move(result.dormant_scalar_projections);
                strict->dormant_scalar_projections+=dormant_scalar.size();
                dormant_adapters=std::move(result.dormant_adapter_functions);
                strict->dormant_adapter_functions+=dormant_adapters.size();
                strict->dormant_adapter_edges+=result.dormant_adapter_edges;
                strict->dormant_adapter_roots+=result.dormant_adapter_roots;
                dormant_strings=std::move(result.dormant_string_functions);
                dormant_string_limits=std::move(result.dormant_string_limits);
                strict->dormant_string_functions+=dormant_strings.size();
                strict->dormant_string_limits+=dormant_string_limits.size();
                strict->dormant_string_edges+=result.dormant_string_edges;
                strict->dormant_string_incoming+=result.dormant_string_incoming;
                strict->dormant_string_roots+=result.dormant_string_roots;
                dormant_floats=std::move(result.dormant_float_functions);
                strict->dormant_float_functions+=dormant_floats.size();
                strict->dormant_float_edges+=result.dormant_float_edges;
                dormant_exceptions=std::move(result.dormant_exception_functions);
                strict->dormant_exception_functions+=dormant_exceptions.size();
                strict->dormant_exception_edges+=result.dormant_exception_edges;
                dormant_shared=std::move(result.dormant_shared_functions);
                strict->dormant_shared_functions+=dormant_shared.size();
                strict->dormant_shared_forms+=result.dormant_shared_forms;
                strict->dormant_shared_requests+=result.dormant_shared_requests;
                strict->dormant_shared_alias_requests+=result.dormant_shared_alias_requests;
                dormant_unique=std::move(result.dormant_unique_functions);
                strict->dormant_unique_functions+=dormant_unique.size();
                strict->dormant_unique_formations+=result.dormant_unique_formations;
                strict->dormant_unique_keys+=result.dormant_unique_keys;
                dormant_throw=result.dormant_throw_helper;
                throw_ctor=result.dormant_throw_constructor;
                strict->dormant_throw_helpers+=dormant_throw!=nullptr;
                strict->dormant_throw_constructors+=throw_ctor!=nullptr;
                dormant_counts=std::move(result.dormant_count_functions);
                dormant_count_limit=result.dormant_count_limit;
                strict->dormant_count_functions+=dormant_counts.size();
                strict->dormant_count_edges+=result.dormant_count_edges;
                strict->dormant_count_links+=result.dormant_count_links;
                strict->dormant_count_atomics+=result.dormant_count_atomics;
                strict->dormant_count_callbacks+=result.dormant_count_callbacks;
                dormant_text=std::move(result.dormant_text_functions);
                dormant_text_tables=std::move(result.dormant_text_tables);
                dormant_text_callees=std::move(result.dormant_text_callees);
                dormant_text_bridges=std::move(result.dormant_text_bridges);
                strict->dormant_text_bridges+=dormant_text_bridges.size();
                dormant_text_relays=std::move(result.dormant_text_relays);
                strict->dormant_text_relays+=dormant_text_relays.size();
                strict->dormant_text_functions+=dormant_text.size();
                strict->dormant_text_tables+=dormant_text_tables.size();
                strict->dormant_text_calls+=result.dormant_text_calls;
                strict->dormant_text_literals+=result.dormant_text_literals;
                static_member_calls=std::move(result.static_member_calls);
                strict->enum_bitwise_declaration_checks+=result.enum_bitwise_declaration_checks;
                strict->byte_bridge_declaration_checks+=result.byte_bridge_declaration_checks;
                strict->byte_service_class_checks+=result.byte_service_class_checks;
                strict->byte_service_declaration_checks+=result.byte_service_declaration_checks;
                strict->static_member_class_checks+=result.static_member_class_checks;
                strict->static_member_declaration_checks+=result.static_member_declaration_checks;
                strict->static_member_body_checks+=result.static_member_body_checks;
                strict->static_member_runtime_calls+=result.static_member_runtime_calls;
                strict->static_member_demand_checks+=result.static_member_demand_checks;
                strict->statements += result.statements;
                strict->expressions += result.expressions;
                strict->returns += result.returns;
                strict->reference_bindings += result.reference_bindings;
                strict->builtin_declarations_skipped += result.builtin_declarations_skipped;
                strict->type_identity_checks += result.type_identity_checks;
                strict->lookup_identity_checks += result.lookup_identity_checks;
                strict->conversion_checks += result.conversion_checks;
                strict->selected_call_checks += result.selected_call_checks;
                strict->template_instance_checks += result.template_instance_checks;
                strict->template_call_checks += result.template_call_checks;
                strict->template_instance_reuses += result.template_instance_reuses;
                strict->constraint_selection_checks += result.constraint_selection_checks;
                strict->specialization_checks += result.specialization_checks;
                strict->normalized_constraint_selection_checks += result.normalized_constraint_selection_checks;
                strict->constant_value_checks += result.constant_value_checks;
                strict->constant_call_checks += result.constant_call_checks;
                strict->runtime_function_checks += result.runtime_function_checks;
                strict->runtime_call_checks += result.runtime_call_checks;
                strict->noexcept_function_checks += result.noexcept_function_checks;
                strict->noexcept_expression_checks += result.noexcept_expression_checks;
                strict->sdk_inert_type_alias_checks += result.sdk_inert_type_alias_checks;
                strict->sdk_inert_opaque_alias_checks += result.sdk_inert_opaque_alias_checks;
                strict->sdk_inert_opaque_forward_checks += result.sdk_inert_opaque_forward_checks;
                strict->sdk_inert_opaque_demand_checks += result.sdk_inert_opaque_demand_checks;
                for (const auto& d : result.findings) {
                    // SourceFiles assigns the first physical input byte the
                    // real location 0. The absence sentinel is kNoLocation,
                    // not zero; keep the true spelling/presumed coordinates.
                    const bool located=d.location!=kNoLocation;
                    strict->findings.push_back({d.code,d.message,located ? unit.positions().file_of(d.location) : path,
                        located ? unit.positions().line_of(d.location) : 0,
                        located ? unit.positions().column_of(d.location) : 0,d.unsupported});
                }
                if(expected_collection&&expected_collection->candidate_eligible&&grouped_declaration_scope&&
                   !options.modes.exceptions&&program_sites) {
                    const bool caller=expected_collection->caller_attempted;
                    const bool provider_ready=!caller&&candidate_source.provider_ready&&
                        provider_source.pending_only(result.findings.size())&&
                        strict->findings.size()==result.findings.size()&&!expected_collection->lowered_units;
                    const bool caller_ready=caller&&candidate_source.caller_ready&&
                        caller_source.pending_only(result.findings.size())&&
                        strict->findings.size()==result.findings.size()+4&&
                        expected_collection->captures[0].observed()&&expected_collection->lowered_units==1;
                    if(caller)expected_collection->caller_source_checked=true;
                    if(provider_ready||caller_ready) {
                        expected_collection->provider_pending=true;
                        expected_collection->candidate_attempted=true;
                        expected_collection->candidate_failure="candidate-local-lowering-incomplete";
                        std::vector<lower::ProgramLowering::DefinitionIdentity> definitions;
                        const auto* provider_plan=provider_ready?&candidate_source.provider.plan:nullptr;
                        const auto* caller_plan=caller_ready?&candidate_source.caller:nullptr;
                        // Private candidate only. Source diagnostics stay;
                        // no scalar summary, optimizer, machine or output.
                        lowering.lower_unit(unit.tree(),graph,analyzer,&definitions,nullptr,nullptr,nullptr,nullptr,
                            nullptr,caller_plan,provider_plan,program_sites);
                        ++expected_collection->lowered_units;
                        sema::NativeExpectedLayoutSource layout;
                        if(provider_ready) {
                            const auto& source=candidate_source.provider;
                            layout={nullptr,source.layout,source.values,source.location};
                            auto& numeric=program_sites->provider_layout;
                            const auto symbol=lowering.existing_variable_symbol(layout.variable);
                            if(symbol==lowir::kNoId)numeric.error="layout-lowered-symbol";
                            else {
                                numeric.error=nullptr;numeric.symbol=symbol;numeric.values=layout.values;numeric.queries=6;
                                numeric.line=unit.positions().line_of(layout.location);
                                numeric.column=unit.positions().column_of(layout.location);
                            }
                        }
                        const unsigned index=caller?1:0;
                        auto& capture=expected_collection->captures[index];
                        capture=cxc::gpu_compile::capture_native_program_source_unit(lowering,*program_sites,
                            definitions,index,provider_plan,caller_plan,provider_ready?&layout:nullptr);
                        if(capture.observed()) {
                            const auto first=strict->findings.size()-result.findings.size();
                            expected_collection->pending[index]=provider_ready?
                                NativeProgramGroupedPending::provider(capture,provider_source,first,strict->findings.size()):
                                NativeProgramGroupedPending::caller(capture,caller_source,first,strict->findings.size());
                        }
                        expected_collection->candidate_failure=capture.observed()?
                            (caller?"candidate-preopt-pending":"candidate-caller-source-pending"):capture.error;
                        return false;
                    }
                    if(caller)expected_collection->candidate_failure=caller_source.failure?
                        caller_source.failure:"candidate-caller-pending-reconciliation";
                    else if(provider_source.pending_only(result.findings.size())) {
                        expected_collection->provider_pending=true;expected_collection->candidate_attempted=true;
                        expected_collection->candidate_failure="candidate-provider-handoff-prerequisite";
                        return false;
                    }
                }
                if(expected_collection&&expected_collection->caller_attempted) {
                    expected_collection->caller_source_checked=true;
                    return false;
                }
                if(expected_collection&&grouped_declaration_scope&&!expected_collection->provider_pending&&
                   !expected_collection->lowered_units&&provider_source.pending_only(result.findings.size())&&
                   strict->findings.size()==result.findings.size()) {
                    expected_collection->provider_pending=true;
                    return false;
                }
                if (!strict->findings.empty()) return strict_result(invocation,*strict);
            }
            if(expected_collection&&expected_collection->caller_attempted)return false;
			if (invocation.dependencies.mode == MakeDependencies::Mode::SideFile) {
                auto headers=unit.dependency_headers(invocation.dependencies.include_system);
                if (strict_dependencies) *strict_dependencies=std::move(headers);
                else write_side_dependencies(invocation,path,headers);
            }
			front_ms += cxc::support::milliseconds_since(start);
			if (invocation.syntax_only && invocation.compile_facts_output.empty() && !invocation.native_strict)
				return true;
            const sema::FunctionEntity* isolated=nullptr;
            if(invocation.recheck) {
                auto& proof=invocation.recheck->proof;
                const auto& diagnostics=*invocation.diagnostic_result;
                isolated=proof.test(*ordinary,ordinary_syntax,ordinary_analysis,graph,
                    *invocation.dependency_facts_result,diagnostics.complete()&&diagnostics.diagnostics.empty());
                if(proof.reused)return true;
            }
            std::vector<lower::ProgramLowering::DefinitionIdentity> emitted;
            std::vector<lower::ProgramLowering::ObjectSlotIdentity> object_slots;
            std::vector<lower::ProgramLowering::IntegerOperationIdentity> integer_operations;
            cxc::support::ScopedPhase lowering_phase(phases?&phases->lowering:nullptr);
			lowering.lower_unit(unit.tree(), graph, analyzer, strict ? &emitted : nullptr, strict ? &object_slots : nullptr,
                selected_loan_slots.empty()?nullptr:&selected_loan_slots,
                selected_integer_candidates.empty()?nullptr:&selected_integer_candidates,
                selected_integer_candidates.empty()?nullptr:&integer_operations,
                unexpected_plan?&*unexpected_plan:nullptr,
                expected_projection?&*expected_projection:nullptr,
                expected_provider?&*expected_provider:nullptr,expected_provider_probe?&expected_provider_probe_sites:(strict?nullptr:program_sites));
            lowering_phase.finish();
            if(isolated&&lowering.existing_function_symbol(isolated)!=lowir::kNoId)
                invocation.recheck->proof.reject("lowered-symbol");
            if(strict&&(borrowed_table||borrowed_lookup)) {
                if(!borrowed_table||!borrowed_lookup||
                   lowering.has_function_entry(borrowed_lookup)||
                   lowering.existing_variable_symbol(borrowed_table)!=lowir::kNoId) {
                    strict->findings.push_back({"CXN0001","borrowed table or lookup reached lowering",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->borrowed_table_absent=true;
            }
            if(strict)for(const auto* f:constant_object_bodies) {
                if(!f||lowering.has_function_entry(f)) {
                    strict->findings.push_back({"CXN0001","constant object body has a lowered entry",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                ++strict->constant_object_absent;
            }
            if(strict&&!dormant_decimal_methods.empty()) {
                std::unordered_set<const sema::FunctionEntity*> seen;
                for(const auto* f:dormant_decimal_methods) {
                    if(!f||f->used||!seen.insert(f).second||lowering.has_function_entry(f)||
                       lowering.existing_function_symbol(f)!=lowir::kNoId) {
                        strict->findings.push_back({"CXN0001","decimal method has a duplicate or lowered entry",path,0,0,true});
                        return strict_result(invocation,*strict);
                    }
                    ++strict->absent_decimal_methods;
                }
                for(const auto& definition:emitted)if(seen.contains(definition.entity)) {
                    strict->findings.push_back({"CXN0001","decimal helper unexpectedly emitted",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                for(const auto* f:dormant_view_methods)if(seen.contains(f)) {
                    strict->findings.push_back({"CXN0001","decimal and view method identities overlap",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
            }
            if(strict)for(const auto* f:dormant_view_methods) {
                if(!f||lowering.has_function_entry(f)) {
                    strict->findings.push_back({"CXN0001","dormant view has a lowered entry",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                ++strict->absent_view_methods;
            }
            std::size_t termination_uses=0;
            if(strict)for(const auto* f:unused_terminators) {
                if(!f||lowering.has_function_entry(f)) {
                    strict->findings.push_back({"CXN0001","unused termination hook has a lowered symbol",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                ++strict->absent_terminators;
                termination_uses+=f->odr_use_observations;
            }
            if(strict&&termination_uses!=strict->dormant_view_failure_calls) {
                strict->findings.push_back({"CXN0001","termination hook gained a late demand",path,0,0,true});
                return strict_result(invocation,*strict);
            }
            if(strict)for(const auto* f:inline_owners) {
                if(!f||lowering.has_function_entry(f)) {
                    strict->findings.push_back({"CXN0001","inline storage body has a lowered symbol",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                ++strict->inline_owner_absent;
            }
            if(strict&&(!dormant_text.empty()||!dormant_text_tables.empty()||!dormant_text_callees.empty()||
                        !dormant_text_bridges.empty()||!dormant_text_relays.empty())) {
                // No demand, including a lowered reference without a body,
                // may cross this non-executable query boundary.
                bool closed=dormant_text.size()==(parser_source?2u:3u)&&dormant_text_tables.size()==2&&dormant_text_callees.size()==2&&
                    (dormant_text_bridges.empty()||dormant_text_bridges.size()==2)&&dormant_text_relays.size()<=2&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                std::unordered_set<const sema::FunctionEntity*> unique;
                for(const auto* list:{&dormant_text,&dormant_text_callees,&dormant_text_bridges,&dormant_text_relays})
                    for(const auto* f:*list)
                        if(!f||!unique.insert(f).second||lowering.existing_function_symbol(f)!=lowir::kNoId)
                            closed=false;
                for(const auto& d:emitted)if(unique.count(d.entity))closed=false;
                for(const auto* v:dormant_text_tables)
                    if(!v||lowering.existing_variable_symbol(v)!=lowir::kNoId)closed=false;
                if(!closed||dormant_text_tables[0]==dormant_text_tables[1]) {
                    strict->findings.push_back({"CXN0001","dormant text query materialized or open",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_text_not_lowered+=dormant_text.size();
                strict->dormant_text_tables_not_lowered+=dormant_text_tables.size();
                strict->dormant_text_callees_not_lowered+=dormant_text_callees.size();
                strict->dormant_text_bridges_absent+=dormant_text_bridges.size();
                strict->dormant_text_relays_absent+=dormant_text_relays.size();
            }
            if(strict&&!dormant_predicates.empty()) {
                std::unordered_set<const sema::FunctionEntity*> isolated_predicates;
                bool closed=!invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                for(const auto* f:dormant_predicates)
                    if(!f||f->used||f->definition_demanded||f->odr_use_observations||f->demand_node||
                       !isolated_predicates.insert(f).second||lowering.existing_function_symbol(f)!=lowir::kNoId)
                        closed=false;
                for(const auto& d:emitted)if(isolated_predicates.count(d.entity))closed=false;
                if(!closed) {
                    strict->findings.push_back({"CXN0001","classification predicate was demanded or emitted",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_predicates_not_lowered+=isolated_predicates.size();
            }
            if(strict&&!dormant_text_fold.empty()) {
                const auto* f=dormant_text_fold.front();
                const auto* g=dormant_text_fold.back();
                const auto* edge=f?f->demands:nullptr;
                bool closed=dormant_text_fold.size()==2&&f&&g&&f!=g&&edge&&edge==f->last_demand&&
                    edge==g->demand_node&&edge->call&&edge->function==g&&!edge->next&&
                    !f->definition_demanded&&!f->odr_use_observations&&!f->demand_node&&
                    g->definition_demanded&&g->odr_use_observations==1&&!g->demands&&!g->last_demand&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                for(const auto* fn:dormant_text_fold)
                    if(!fn||fn->used||lowering.has_function_entry(fn)||
                       lowering.existing_function_symbol(fn)!=lowir::kNoId)closed=false;
                for(const auto& definition:emitted)if(definition.entity==f||definition.entity==g)closed=false;
                if(!closed) {
                    strict->findings.push_back({"CXN0001","text recurrence requires a closed non-emitted unit",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                ++strict->dormant_text_fold_edges;
                strict->dormant_text_fold_absent+=dormant_text_fold.size();
            }
            if(strict&&!dormant_scalar.empty()) {
                std::unordered_set<const sema::FunctionEntity*> unique;
                bool closed=(dormant_scalar.size()==4||dormant_scalar.size()==5)&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                for(const auto* f:dormant_scalar)
                    if(!f||!unique.insert(f).second||f->used||f->definition_demanded||f->odr_use_observations||
                       f->demand_node||f->demands||lowering.has_function_entry(f)||
                       lowering.existing_function_symbol(f)!=lowir::kNoId)closed=false;
                for(const auto& definition:emitted)if(unique.count(definition.entity))closed=false;
                if(!closed) {
                    strict->findings.push_back({"CXN0001","scalar projection requires a closed non-emitted unit",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_scalar_absent+=unique.size();
            }
            if(strict&&!dormant_floats.empty()) {
                // Three readers, fifteen predicates and an implicit move.
                // The closed string conversion adds one reader edge and
                // one implicit copy. Both forms have two external copies.
                std::unordered_set<const sema::FunctionEntity*> unique;
                const bool client=dormant_floats.size()==20&&strict->dormant_float_edges==20&&
                    dormant_decimal_methods.size()>=47&&dormant_view_methods.size()>=9;
                bool closed=(client||(dormant_floats.size()==19&&strict->dormant_float_edges==18))&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                unsigned incoming=0;
                for(const auto* f:dormant_floats) {
                    if(!f||!unique.insert(f).second||f->used||f->definition_demanded||
                       lowering.has_function_entry(f)||lowering.existing_function_symbol(f)!=lowir::kNoId)
                        closed=false;
                    if(f)incoming+=f->odr_use_observations;
                }
                for(const auto& definition:emitted)if(unique.count(definition.entity))closed=false;
                if(client) {
                    for(const auto* f:dormant_decimal_methods)if(unique.contains(f))closed=false;
                    for(const auto* f:dormant_view_methods)if(unique.contains(f))closed=false;
                }
                if(!closed||incoming+2!=strict->dormant_float_edges) {
                    strict->findings.push_back({"CXN0001","floating classifier requires a closed non-emitted unit",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_float_absent+=unique.size();
            }
            if(strict&&(!dormant_strings.empty()||!dormant_string_limits.empty()||!dormant_adapters.empty())) {
                // 127 members, one implicit destructor, one allocator
                // constructor, 19 operators/templates and two exceptions.
                bool closed=dormant_strings.size()==(parser_source?148u:150u)&&dormant_string_limits.size()==2&&
                    dormant_string_limits.front()!=dormant_string_limits.back()&&dormant_throw&&throw_ctor&&
                    dormant_floats.size()==20&&dormant_decimal_methods.size()>=100&&
                    dormant_view_methods.size()>=37&&!inline_owners.empty()&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                std::unordered_set<const sema::FunctionEntity*> unique;
                for(const auto* f:dormant_strings)
                    if(!f||f->used||!unique.insert(f).second||f==dormant_throw||f==throw_ctor||
                       lowering.has_function_entry(f)||lowering.existing_function_symbol(f)!=lowir::kNoId)closed=false;
                const auto string_count=unique.size();
                // Eight adapter bodies, the implicit virtual destructor,
                // two private delegates and one public ABI text overload.
                if(!dormant_adapters.empty()&&dormant_adapters.size()!=12)closed=false;
                for(const auto* f:dormant_adapters)
                    if(!f||f->used||f->definition_demanded||!unique.insert(f).second||f==dormant_throw||f==throw_ctor||
                       lowering.has_function_entry(f)||lowering.existing_function_symbol(f)!=lowir::kNoId)closed=false;
                for(const auto* v:dormant_string_limits)
                    if(!v||!v->is_static||!v->is_constexpr||
                       lowering.existing_variable_symbol(v)!=lowir::kNoId)closed=false;
                for(const auto& def:emitted)if(unique.contains(def.entity))closed=false;
                for(const auto* family:{&dormant_decimal_methods,&dormant_view_methods,&dormant_floats,&inline_owners})
                    for(const auto* f:*family)if(unique.contains(f))closed=false;
                if(!closed) {
                    strict->findings.push_back({"CXN0001","owning string declarations have overlapping or emitted entities",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_string_absent+=string_count+dormant_string_limits.size();
                strict->dormant_adapter_absent+=unique.size()-string_count;
            }
            if(strict&&(dormant_throw||throw_ctor)) {
                bool closed=dormant_throw&&throw_ctor&&dormant_throw!=throw_ctor&&
                    dormant_throw->odr_use_observations==(dormant_strings.empty()?0u:5u)&&
                    throw_ctor->odr_use_observations==1&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                for(const auto* f:{dormant_throw,throw_ctor})
                    if(!f||f->used||f->definition_demanded||lowering.has_function_entry(f)||
                       lowering.existing_function_symbol(f)!=lowir::kNoId)closed=false;
                for(const auto& def:emitted)if(def.entity==dormant_throw||def.entity==throw_ctor)closed=false;
                if(!closed) {
                    strict->findings.push_back({"CXN0001","inactive throw or exception constructor acquired a physical demand",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_throw_absent+=2;
            }
            if(strict&&(!dormant_counts.empty()||dormant_count_limit)) {
                // Three of the nine sites call the trap builtin. The
                // remaining six must still be the exact incoming ODR
                // observations for the checked member identities.
                bool closed=dormant_counts.size()==12&&dormant_count_limit&&
                    lowering.existing_variable_symbol(dormant_count_limit)==lowir::kNoId&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                std::unordered_set<const sema::FunctionEntity*> unique;
                unsigned incoming=0;
                for(const auto* f:dormant_counts) {
                    if(!f||!unique.insert(f).second||f->used||f->definition_demanded||
                       lowering.has_function_entry(f)||lowering.existing_function_symbol(f)!=lowir::kNoId)
                        closed=false;
                    if(f)incoming+=f->odr_use_observations;
                }
                for(const auto& definition:emitted)if(unique.contains(definition.entity))closed=false;
                if(!closed||incoming+3!=strict->dormant_count_edges) {
                    strict->findings.push_back({"CXN0001","shared counter acquired a symbol or runtime demand",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_count_not_lowered+=unique.size();
                ++strict->dormant_count_limit_absent;
            }
            if(strict&&!dormant_shared.empty()) {
                // The control callbacks, friend factory declaration and
                // its definition must all remain unrequested and absent.
                std::unordered_set<const sema::FunctionEntity*> declarations;
                bool closed=dormant_shared.size()==71&&strict->dormant_shared_forms==15&&
                    strict->dormant_shared_requests==53&&strict->dormant_shared_alias_requests==11&&
                    strict->dormant_count_not_lowered==12&&strict->dormant_count_limit_absent==1&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                for(const auto* f:dormant_shared) {
                    if(!f||!declarations.insert(f).second||f->used||f->definition_demanded||f->odr_use_observations||
                       f->demand_node||f->demands||f->last_demand||f->instantiated||f->explicit_instantiation||
                       f->extern_instantiation||f->explicit_specialization||
                       lowering.has_function_entry(f)||lowering.existing_function_symbol(f)!=lowir::kNoId)
                        closed=false;
                }
                for(const auto& definition:emitted) {
                    const auto* f=definition.entity;
                    if(f&&(declarations.contains(f)||declarations.contains(f->primary)||
                           declarations.contains(sema::PatternOf(f))))closed=false;
                }
                if(!closed) {
                    strict->findings.push_back({"CXN0001","shared owner requires closed, non-emitted declarations",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_shared_not_lowered+=declarations.size();
            }
            if(strict&&!dormant_unique.empty()) {
                // A dependent owner or deleter signature never permits an
                // emitted function, a pending reference or a runtime edge.
                std::unordered_set<const sema::FunctionEntity*> unique;
                bool closed=dormant_unique.size()==36&&strict->dormant_unique_formations==8&&
                    strict->dormant_unique_keys==10&&!invocation.strict_program&&!invocation.ownership&&
                    !invocation.provisional_runtime&&!provider&&!importer&&!program_unit&&!program_sites&&
                    !expected_collection;
                for(const auto* f:dormant_unique) {
                    if(!f||!unique.insert(f).second||f->used||f->definition_demanded||f->odr_use_observations||
                       f->demand_node||f->demands||f->last_demand||
                       lowering.has_function_entry(f)||lowering.existing_function_symbol(f)!=lowir::kNoId)
                        closed=false;
                }
                for(const auto& definition:emitted) {
                    const auto* f=definition.entity;
                    if(f&&(unique.contains(f)||unique.contains(f->primary)||unique.contains(sema::PatternOf(f))))
                        closed=false;
                }
                if(!closed) {
                    strict->findings.push_back({"CXN0001","unique owner requires closed, non-emitted declarations",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_unique_not_lowered+=unique.size();
            }
            if(strict&&!dormant_exceptions.empty()) {
                // Reconcile the independent symbol index before these
                // identities disappear. Even a declaration without a
                // body is disallowed, as are late runtime references.
                std::unordered_set<const sema::FunctionEntity*> unique;
                bool closed=dormant_exceptions.size()==21&&strict->dormant_exception_edges==11&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                unsigned edges=0;
                for(const auto* f:dormant_exceptions) {
                    if(!f||!unique.insert(f).second||f->used||f->definition_demanded||
                       lowering.has_function_entry(f)||lowering.existing_function_symbol(f)!=lowir::kNoId)
                        closed=false;
                    if(f)edges+=f->odr_use_observations;
                }
                for(const auto& definition:emitted)if(unique.count(definition.entity))closed=false;
                if(!closed||edges!=strict->dormant_exception_edges) {
                    strict->findings.push_back({"CXN0001","exception handle requires a closed non-emitted unit",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_exception_not_lowered+=unique.size();
            }
            if(strict&&!dormant_searches.empty()) {
                // Observe while both the typed graph and the lowering symbol
                // table live. Even a symbol without an emitted body is a use.
                std::unordered_set<const sema::FunctionEntity*> unique;
                bool closed=dormant_searches.size()==8&&strict->dormant_search_edges==5&&
                    !invocation.strict_program&&!invocation.ownership&&!invocation.provisional_runtime&&
                    !provider&&!importer&&!program_unit&&!program_sites&&!expected_collection;
                for(const auto* f:dormant_searches)
                    if(!f||!unique.insert(f).second||lowering.existing_function_symbol(f)!=lowir::kNoId)
                        closed=false;
                for(const auto& definition:emitted)if(unique.count(definition.entity))closed=false;
                if(!closed) {
                    strict->findings.push_back({"CXN0001","dormant byte search requires a closed non-emitted unit",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                strict->dormant_search_not_lowered+=unique.size();
            }
            if(program_sites&&!strict&&expected_provider) {
                auto& numeric=program_sites->provider_layout;
                numeric.error=expected_layout.error;
                if(expected_layout.observed()) {
                    // Real lowering identity while the exact source graph
                    // still lives. No textual symbol search or new demand.
                    const auto symbol=lowering.existing_variable_symbol(expected_layout.variable);
                    if(symbol==lowir::kNoId)numeric.error="layout-lowered-symbol";
                    else {
                        numeric.symbol=symbol;numeric.values=expected_layout.values;numeric.queries=6;
                        numeric.line=unit.positions().line_of(expected_layout.location);
                        numeric.column=unit.positions().column_of(expected_layout.location);
                    }
                }
            }
            if(strict&&expected_provider_probe) {
                // Consume actual same-graph lowering identities now, before
                // generic runtime/ABI validation or any object transaction.
                // A complete numeric witness can reach the diagnostic-only
                // selection barrier; it proves no machine/ELF/runtime property.
                const auto& p=lowering.program();
                const auto& exact=*expected_provider_probe;
                bool functions=emitted.size()==3&&checked_functions.size()==3;
                std::unordered_set<uint32_t> seen;
                for(const auto& def:emitted) {
                    unsigned matches=0;
                    for(const auto& ret:exact.plan.returns)matches+=ret.function==def.entity;
                    if(matches!=1||def.symbol!=lowering.existing_function_symbol(def.entity)||
                       def.symbol>=p.symbols.size()||p.symbols[def.symbol].kind!=lowir::SymbolKind::FunctionDefinition||
                       p.symbols[def.symbol].detail!=def.function_index||def.function_index>=p.functions.size()||
                       !p.functions[def.function_index].body||!seen.insert(def.symbol).second)functions=false;
                }
                unsigned all_definitions=0;
                for(const auto& sym:p.symbols)all_definitions+=sym.kind==lowir::SymbolKind::FunctionDefinition;
                const auto& counts=lowering.counters();
                if(functions&&seen.size()==3&&all_definitions==3&&
                   counts.expected_provider_plans==1&&counts.expected_provider_returns==3&&counts.expected_provider_stores==8)
                    strict->expected_provider_preopt_functions=3;
                const auto actual=lowering.existing_variable_symbol(exact.layout);
                const auto data=cxc::gpu_compile::observe_strict_expected_provider_data(p,actual,exact.values);
                if(data.observed()) {
                    strict->expected_provider_preopt_data_objects=1;
                    strict->expected_provider_preopt_data_items=data.items;
                    strict->expected_provider_preopt_data_bytes=data.bytes;
                    strict->expected_provider_preopt_data_alignment=data.alignment;
                }else strict->findings.push_back({"CXN0001",std::string("expected provider preopt data observation: ")+data.error,path,0,0,true});
                if(strict->expected_provider_preopt_functions!=3)
                    strict->findings.push_back({"CXN0001","expected provider preopt emitted identities differ",path,0,0,true});
                cxc::gpu_compile::NativeStrictExpectedProviderReturns returns;
                std::array<cxc::gpu_compile::NativeStrictExpectedProviderReturnIdentity,3> identities{};
                if(data.observed()&&strict->expected_provider_preopt_functions==3) {
                    bool source_identity=true;
                    for(unsigned i=0;i<identities.size();++i) {
                        const auto& src=exact.plan.returns[i];auto& id=identities[i];
                        id.symbol=lowering.existing_function_symbol(src.function);
                        id.error=src.enumerator!=nullptr;
                        if(id.error) {
                            if(!src.enumerator->facts||!src.enumerator->facts->entity||
                               src.enumerator->facts->entity->kind!=sema::EntityKind::Enumerator||
                               src.enumerator->facts->value>255)source_identity=false;
                            else id.enum_bits=src.enumerator->facts->value;
                        }
                    }
                    if(source_identity)
                        returns=cxc::gpu_compile::observe_strict_expected_provider_returns(p,identities,expected_provider_probe_sites);
                    else returns.error="source identity";
                }
                if(returns.observed()) {
                    strict->expected_provider_preopt_return_functions=returns.functions;
                    strict->expected_provider_preopt_return_regions=returns.regions;
                    strict->expected_provider_preopt_return_instructions=returns.instructions;
                    strict->expected_provider_preopt_return_uses=returns.uses;
                    strict->expected_provider_preopt_return_cfg_blocks=returns.cfg_blocks;
                    strict->expected_provider_preopt_return_errors=returns.errors;
                    strict->expected_provider_preopt_return_values=returns.values;
                }else strict->findings.push_back({"CXN0001",std::string("expected provider preopt return observation: ")+returns.error,path,0,0,true});
                // Transfer only the full, already checked numeric witness.
                // The enclosing driver must independently recheck it after
                // finish, and always refuse even if selection completes.
                if(selection_probe&&!*selection_probe&&returns.observed()&&data.observed()&&
                   strict->expected_provider_preopt_pending&&strict->expected_source_pending==3&&
                   strict->findings.empty()) {
                    selection_probe->emplace(ExpectedProviderSelectionProbe{
                        actual,exact.values,identities,std::move(expected_provider_probe_sites)});
                    return true;
                }
                strict->findings.push_back({"CXN0001",returns.observed()?
                    "expected provider preopt normal return regions observed; physical machine/ELF/ABI and return lifetime/runtime proof remain unsupported":
                    "expected provider preopt observation incomplete; physical ELF/ABI and return lifetime/runtime proof remain unsupported",path,0,0,true});
                return strict_result(invocation,*strict);
            }
            if(importer && module_calls.size()!=module_import_result->semantic.imported_calls) {
                std::cerr<<"ERROR: "<<path<<": native module import lowering introduced an unchecked call event\n";return false;
            }
            if (strict) {
                // Reconcile identities while the typed semantic graph lives.
                // An omitted definition is not necessarily a runtime body:
                // only a checked constexpr entity with an actual successful
                // constant-call observation can be counted as compile-only.
                std::unordered_set<const sema::FunctionEntity*> remaining(
                    checked_functions.begin(),checked_functions.end());
                const std::unordered_set<const sema::FunctionEntity*> static_members(checked_static_members.begin(),checked_static_members.end());
                std::unordered_set<uint32_t> indices;
                std::optional<StrictByteSource> byte_source;
                if(byte_plan.record) {
                    if(!pairs||integral_plan.record||!checked_pair_functions.empty()||!pair_calls.empty()||invocation.ownership||
                       invocation.strict_program||invocation.provisional_runtime||provider||importer||program_unit||
                       program_sites||expected_collection||strict->empty_translation_unit||strict->unexpected_lowir_pending||
                       strict->expected_provider_preopt_pending||!static_member_calls.empty()||
                       !byte_source.emplace(byte_plan).prepare(pairs->bytes,*strict,remaining)) {
                        strict->findings.push_back({"CXN0001","incomplete byte dispatch source graph",path,0,0,true});
                        return strict_result(invocation,*strict);
                    }
                }

                std::optional<StrictIntegralSource> integral_source;
                if(integral_plan.record) {
                    if(!pairs||!checked_pair_functions.empty()||!pair_calls.empty()||invocation.ownership||
                       invocation.strict_program||invocation.provisional_runtime||provider||importer||program_unit||
                       program_sites||expected_collection||strict->empty_translation_unit||strict->unexpected_lowir_pending||
                       strict->expected_provider_preopt_pending||!static_member_calls.empty()||
                       !integral_source.emplace(integral_plan).prepare(pairs->integral,*strict,remaining)) {
                        strict->findings.push_back({"CXN0001","incomplete integral dispatch source graph",path,0,0,true});
                        return strict_result(invocation,*strict);
                    }
                }
                std::optional<StrictPairSource> pair_source;
                if(!checked_pair_functions.empty()||!pair_calls.empty()) {
                    if(!pairs||!pairs->contracts.functions.empty()||invocation.ownership||invocation.strict_program||
                       invocation.provisional_runtime||provider||importer||program_unit||program_sites||expected_collection||
                       strict->empty_translation_unit||strict->unexpected_lowir_pending||strict->expected_provider_preopt_pending||
                       checked_pair_functions.empty()||checked_pair_functions.size()>256||pair_calls.size()>32768) {
                        strict->findings.push_back({"CXN0001","pair proof requires bounded same-unit by-value definitions",path,0,0,true});
                        return strict_result(invocation,*strict);
                    }
                    pair_source.emplace();
                    strict->pair.functions=checked_pair_functions.size();strict->pair.calls=pair_calls.size();
                    for(uint32_t i=0;i<checked_pair_functions.size();++i) {
                        const auto* f=checked_pair_functions[i];
                        if(!f||!remaining.count(f)||!pair_source->functions.emplace(f,i).second) {
                            strict->findings.push_back({"CXN0001","missing or duplicate checked pair source entity",path,0,0,true});
                            return strict_result(invocation,*strict);
                        }
                    }
                }
                std::unordered_map<const sema::FunctionEntity*,uint32_t> emitted_entities,emitted_symbols;
                std::unordered_set<const sema::FunctionEntity*> mutable_bool_entities,array_view_entities;
                std::unordered_map<const sema::FunctionEntity*,const sema::Entity*> enum_entities;
                for(const auto& p:enum_parameters)
                    if(!p.function||!p.parameter||p.parameter->kind!=sema::EntityKind::Parameter||
                       p.parameter->owner!=p.function->scope||!enum_entities.emplace(p.function,p.parameter).second)
                        strict->findings.push_back({"CXN0001","duplicate or unsupported exact enum parameter identity",path,0,0,true});
                for(const auto& p:array_view_parameters)
                    if(p.parameter!=0||!array_view_entities.insert(p.function).second)
                        strict->findings.push_back({"CXN0001","duplicate or unsupported readonly byte view identity",path,0,0,true});
                for(const auto& p:mutable_bool_parameters)
                    if(p.parameter!=0||!mutable_bool_entities.insert(p.function).second)
                        strict->findings.push_back({"CXN0001","duplicate or unsupported mutable bool parameter identity",path,0,0,true});
                for (const auto& definition : emitted) {
                    if (!remaining.erase(definition.entity) ||
                        !indices.insert(definition.function_index).second) {
                        strict->findings.push_back({"CXN0001","emitted function has no unique checked source entity",
                            path,0,0,true});
                        continue;
                    }
                    const auto& program=lowering.program();
                    const auto* entity=definition.entity;
                    const auto fail_abi=[&](const char* why) {
                        const uint32_t loc=entity && entity->body && entity->body->body ? entity->body->body->location:kNoLocation;
                        strict->findings.push_back({"CXN0001",why,loc==kNoLocation?path:unit.positions().file_of(loc),
                            loc==kNoLocation?0:unit.positions().line_of(loc),loc==kNoLocation?0:unit.positions().column_of(loc),true});
                    };
                    if(!entity || !entity->name || !entity->type || !entity->type->canonical ||
                        definition.symbol>=program.symbols.size() || definition.function_index>=program.functions.size() ||
                        definition.abi_object_name.empty() || graph.asm_label(entity) || entity->overloadable) {
                        fail_abi("checked function lacks an exact typed ABI symbol identity");continue;
                    }
                    const auto& s=program.symbols[definition.symbol];
                    const auto& f=program.functions[definition.function_index];
                    if(s.kind!=lowir::SymbolKind::FunctionDefinition || s.detail!=definition.function_index ||
                        f.signature>=program.signatures.size()) {
                        fail_abi("typed function lacks its actual lowered ABI signature");continue;
                    }
                    const auto* type=entity->type->canonical;
                    const auto& sig=program.signatures[f.signature];
                    const auto scalar=[](const sema::Type* t,bool allow_void) {
                        if(!t || t->kind!=sema::TypeKind::Fundamental)return false;
                        return t->fundamental==FundamentalType::Int || t->fundamental==FundamentalType::UnsignedInt ||
                            t->fundamental==FundamentalType::Bool ||
                            (t->target==target_model::Target::Linux&&(t->fundamental==FundamentalType::UnsignedLongInt||t->fundamental==FundamentalType::LongInt)&&
                             FundamentalTypeSize(t->fundamental,t->target)==8) ||
                            (allow_void && t->fundamental==FundamentalType::Void);
                    };
                    const bool direct_static_member=static_members.count(entity);
                    if(direct_static_member&&(!entity->member||!entity->is_static||entity->has_implicit_object()||entity->is_virtual||entity->explicit_object)) {
                        fail_abi("checked static member has an unsupported implicit object or virtual ABI");continue;
                    }
                    const bool direct_mutable_bool=mutable_bool_entities.count(entity);
                    const bool direct_array_view=array_view_entities.count(entity);
                    const auto checked_enum=enum_entities.find(entity);
                    const bool direct_enum_entity=checked_enum!=enum_entities.end();
                    const bool checked_pair=pair_source&&pair_source->functions.count(entity);
                    bool valid=!checked_pair&&type->kind==sema::TypeKind::Function && !type->variadic &&
                        sig.boundary.arity==ir_model::CAM_FIXED && !sig.boundary.result_classes &&
                        type->param_count==sig.parameter_count && scalar(type->element,true) &&
                        sig.result==lowering.storage_type(type->element);
                    if(valid) {
                        const auto* params=program.parameters_of(sig);
                        for(uint32_t i=0;i<type->param_count;++i) {
                            const auto* param=type->params[i];
                            const auto tag=invocation.ownership?sema::NativeStrictSummarySet::type_tag(param):255;
                            const bool direct_ref=direct_mutable_bool&&!invocation.ownership&&i==0&&type->param_count==1&&
                                param->kind==sema::TypeKind::LValueReference&&!param->cv&&param->element&&
                                param->element->kind==sema::TypeKind::Fundamental&&!param->element->cv&&
                                param->element->fundamental==FundamentalType::Bool&&
                                params[i].type==lowir::Type::pointer(8)&&params[i].pass==ir_model::PPM_BY_ADDRESS&&params[i].object_bytes==1;
                            const bool direct_view=direct_array_view&&!invocation.ownership&&i==0&&type->param_count==2&&
                                param->kind==sema::TypeKind::LValueReference&&!param->cv&&param->element&&
                                param->element->kind==sema::TypeKind::Array&&param->element->bound==4&&
                                param->element->element&&param->element->element->kind==sema::TypeKind::Fundamental&&
                                param->element->element->cv==sema::kConst&&param->element->element->fundamental==FundamentalType::UnsignedChar&&
                                params[i].type==lowir::Type::pointer(8)&&params[i].pass==ir_model::PPM_BY_ADDRESS&&params[i].object_bytes==4;
                            // Only a source-checked enum definition's exact bound parameter may
                            // cross this ABI boundary. Width alone is not a typed proof.
                            const auto* en=param&&param->kind==sema::TypeKind::Enum&&param->entity&&
                                param->entity->kind==sema::EntityKind::Enum?static_cast<const sema::EnumEntity*>(param->entity):nullptr;
                            const auto* underlying=en?en->underlying:nullptr;
                            const bool direct_enum=direct_enum_entity&&!invocation.ownership&&i==0&&type->param_count==1&&
                                type->element->kind==sema::TypeKind::Fundamental&&type->element->fundamental==FundamentalType::Bool&&
                                sig.result==lowir::Type::scalar(lowir::TypeKind::U8)&&en&&en->defined&&en->scoped&&en->fixed&&
                                en->definition&&!en->templ&&!param->cv&&param->canonical==en->type->canonical&&
                                checked_enum->second->type&&checked_enum->second->type->canonical==param->canonical&&
                                underlying&&underlying->kind==sema::TypeKind::Fundamental&&!underlying->cv&&
                                underlying->target==target_model::Target::Linux&&underlying->fundamental==FundamentalType::UnsignedChar&&
                                FundamentalTypeSize(underlying->fundamental,underlying->target)==1&&
                                lowering.storage_type(param)==lowir::Type::scalar(lowir::TypeKind::U8)&&
                                params[i].type==lowir::Type::scalar(lowir::TypeKind::U8)&&
                                params[i].pass==ir_model::PPM_DIRECT&&!params[i].object_bytes&&!params[i].classes;
                            if(direct_enum_entity&&!direct_enum){valid=false;break;}
                            const bool borrow=direct_ref||direct_view||(tag>=5&&tag<=7&&params[i].type==lowir::Type::pointer(8)&&
                                params[i].pass==ir_model::PPM_BY_ADDRESS&&params[i].object_bytes==(tag==7?1u:4u));
                            if((!borrow&&!direct_enum&&(!scalar(param,false) || params[i].type!=lowering.storage_type(param) ||
                               params[i].pass!=ir_model::PPM_DIRECT || params[i].object_bytes)) || params[i].classes) {
                                valid=false;break;
                            }
                        }
                    }
                    if(forwarding.forward) {
                        if(direct_static_member||direct_mutable_bool||direct_array_view||direct_enum_entity||
                           checked_pair||entity!=forwarding.forward||!pairs||
                           !pairs->parser.by_index.emplace(definition.function_index,definition.symbol).second) {
                            fail_abi("unmatched forwarding definition");continue;
                        }
                        pairs->parser.forward.caller_object=definition.abi_object_name;
                    } else if(parser_source) {
                        if(direct_static_member||direct_mutable_bool||direct_array_view||direct_enum_entity||
                           checked_pair||!parser_source->definition(entity,definition.function_index,definition.symbol,
                                                                    program,pairs->parser)) {
                            fail_abi("parser definition lacks an exact semantic identity");continue;
                        }
                    } else if(byte_source) {
                        if(direct_static_member||direct_mutable_bool||direct_array_view||direct_enum_entity||
                           !byte_source->definition(entity,definition.function_index,definition.symbol,program,pairs->bytes)) {
                            fail_abi("byte dispatch definition or parameter binding differs");continue;
                        }
                    } else if(integral_source) {
                        if(direct_static_member||direct_mutable_bool||direct_array_view||direct_enum_entity||
                           !integral_source->definition(entity,definition.function_index,definition.symbol,program,pairs->integral)) {
                            fail_abi("integral dispatch definition identity or parameter binding differs");continue;
                        }
                    } else if(checked_pair) {
                        if(direct_static_member||direct_mutable_bool||direct_array_view||direct_enum_entity||
                           !pair_source->definition(entity,definition.function_index,definition.symbol,program,*pairs)) {
                            fail_abi("actual pair parameters or return differ from the checked by-value declaration");continue;
                        }
                    } else if(!valid) {fail_abi("actual lowered signature differs from the checked scalar source ABI");continue;}
                    const bool c_name=entity->c_linkage || s.metadata.role==ir_model::SR_ENTRY;
                    if(c_name ? definition.abi_object_name!=entity->name->spelling :
                           definition.abi_object_name.compare(0,2,"_Z")!=0) {
                        fail_abi("actual typed mangler result does not match C or Itanium symbol contract");continue;
                    }
                    const bool fallback=s.metadata.binding==ir_model::SBM_INTERNAL && !s.metadata.object;
                    const auto name_id=s.metadata.object?s.metadata.object:s.name;
                    std::string name=program.spelling(name_id);
                    if(fallback)name="@"+name;
                    else if(name!=definition.abi_object_name) {
                        fail_abi("lowered object name differs from actual typed ABI mangler result");continue;
                    }
                    if(provider) {
                        auto exported=provider_export_entities.find(entity);
                        if(exported!=provider_export_entities.end()) {
                            if(!entity->c_linkage||fallback||name!=exported->second||
                               (s.metadata.binding!=ir_model::SBM_STRONG&&s.metadata.binding!=ir_model::SBM_DEFAULT)||s.metadata.visibility!=ir_model::SV_DEFAULT) {
                                fail_abi("native module export entity disagrees with its actual lowered C ABI definition");continue;
                            }
                            provider_export_entities.erase(exported);
                        }
                    }
                    if(invocation.ownership && !invocation.ownership->add(*entity,graph,definition.symbol,name)) {
                        fail_abi("unsupported or duplicate in-process function summary");continue;
                    }
                    emitted_symbols.emplace(entity,definition.symbol);
                    if(direct_mutable_bool)strict->mutable_bool_symbols.push_back(definition.symbol);
                    if(direct_array_view)strict->array_view_symbols.push_back(definition.symbol);
                    if(direct_enum_entity)++strict->enum_abi_parameter_checks;
                    if(direct_static_member)++strict->static_member_abi_checks;
                    strict->abi_source_symbols.push_back({definition.symbol,std::move(name),
                        static_cast<uint8_t>(fallback?0:(c_name?2:1)),s.metadata.binding,s.metadata.visibility});
                    emitted_entities.emplace(definition.entity,definition.function_index);
                    strict->runtime_function_indices.push_back(definition.function_index);
                    ++strict->functions;
                }
                if(forwarding.forward) {
                    if(!pairs||!invocation.parser_import||
                       !select_parser_forward(forwarding,*invocation.parser_import,emitted_symbols,lowering,
                                              unit.positions(),integer_operations,pairs->parser)) {
                        strict->findings.push_back({"CXN0001","forwarding call lost its source or LowIR identity",path,0,0,true});
                        return strict_result(invocation,*strict);
                    }
                    // The unique selected Call now belongs to the forwarding
                    // contract. The scalar pass consumes arithmetic only.
                    integer_operations.clear();
                    strict->parser_forward=true;
                }
                if(parser_source) {
                    if(!parser_source->finish(emitted_symbols,lowering,lowering.program(),unit.positions(),
                                              integer_operations,pairs->parser)||
                       pairs->parser.calls!=strict->runtime_call_checks) {
                        strict->findings.push_back({"CXN0001","parser calls or literals lack unique lowered sites",path,0,0,true});
                        return strict_result(invocation,*strict);
                    }
                    strict->parser_source=true;
                }
                if(byte_source&&!byte_source->finish(emitted_symbols,lowering,lowering.program(),
                                                      integer_operations,pairs->bytes,*strict)) {
                    strict->findings.push_back({"CXN0001","byte call, initializer or literal differs from selected lowering",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                if(integral_source&&!integral_source->finish(emitted_symbols,lowering,lowering.program(),
                                                            integer_operations,pairs->integral,*strict)) {
                    strict->findings.push_back({"CXN0001","integral call, aggregate or operation differs from selected lowering",path,0,0,true});
                    return strict_result(invocation,*strict);
                }
                if(pair_source&&!pair_source->calls(pair_calls,emitted_symbols,lowering.program(),unit.positions(),*pairs,strict->pair))
                    strict->findings.push_back({"CXN0001","pair calls lack exact checked same-unit source and LowIR identities",path,0,0,true});
                if(invocation.ownership) {
                    auto& own=*invocation.ownership;
                    for(const auto& e:ownership_edges) {
                        const auto from=emitted_symbols.find(e.caller),to=emitted_symbols.find(e.callee);
                        uint32_t target=lowir::kNoId;
                        if(to!=emitted_symbols.end())target=to->second;
                        else if(e.callee&&own.match_external(*e.callee,graph)) {
                            std::string name;sema::NativeStrictSummarySet::external_name(*e.callee,graph,name);
                            const auto i=own.external.find(name);
                            if(i!=own.external.end()&&own.functions[i->second].unit<own.units)target=own.functions[i->second].symbol;
                        }
                        if(from==emitted_symbols.end()||target==lowir::kNoId||!own.edge(from->second,target)) {
                            strict->findings.push_back({"CXN0001","in-process call summary lacks actual checked definition or exceeds graph budget",path,
                                unit.positions().line_of(e.location),unit.positions().column_of(e.location),true});break;
                        }
                        if(program_unit&&support_entities.count(e.callee)) {
                            const auto found=own.ids.find(target);
                            if(found==own.ids.end()||own.functions[found->second].unit>=group->units.size()||
                               !group->units[own.functions[found->second].unit].support||
                               group->units[own.functions[found->second].unit].package!=program_unit->package) {
                                strict->findings.push_back({"CXN0001","Strict module support call lacks checked same-package physical definition",path,
                                    unit.positions().line_of(e.location),unit.positions().column_of(e.location),true});break;
                            }
                            used_support_entities.insert(e.callee);group->used_support_units.insert(own.functions[found->second].unit);
                            ++program_unit->support_calls;++group->support_calls;
                        }
                    }
                    if(program_unit&&used_support_entities.size()!=support_entities.size())
                        strict->findings.push_back({"CXN0001","Strict module provider has unused support prototype",path,0,0,true});
                    if(program_unit&&program_unit->support)program_unit->support_functions=emitted_symbols.size();
                    ++own.units;
                }
                if(provider && !provider_export_entities.empty())
                    strict->findings.push_back({"CXN0001","native module typed export has no actual checked lowered definition",path,0,0,true});
                if(!dormant_selectors.empty()) {
                    std::unordered_set<const sema::FunctionEntity*> seen;
                    for(const auto* f:dormant_selectors) {
                        if(!f||f->used||f->definition_demanded||!seen.insert(f).second||
                           emitted_entities.contains(f)||remaining.count(f)||
                           lowering.existing_function_symbol(f)!=lowir::kNoId) {
                            strict->findings.push_back({"CXN0001","value selector was demanded or emitted",path,0,0,true});
                            return strict_result(invocation,*strict);
                        }
                        ++strict->selector_not_lowered;
                    }
                }
                std::unordered_map<const sema::FunctionEntity*,const syntax::Expr*> undemanded_tests;
                for(const auto& p:enum_parameters) {
                    if(!p.undemanded_test||!remaining.count(p.function))continue;
                    if(!p.function||!enum_entities.contains(p.function)||emitted_entities.contains(p.function)||
                       lowering.existing_function_symbol(p.function)!=lowir::kNoId||
                       !undemanded_tests.emplace(p.function,p.undemanded_test).second)
                        strict->findings.push_back({"CXN0001","undemanded inline enum body has inconsistent lowering identity",path,0,0,true});
                }
                std::unordered_set<const sema::FunctionEntity*> witnessed;
                for (const auto& proof : graph.constant_call_proofs)
                    witnessed.insert(proof.function);
                for (const auto* function : checked_functions) {
                    if (!remaining.count(function)) continue;
                    if(undemanded_tests.contains(function)) {
                        ++strict->unused_inline_enum_functions;
                        continue;
                    }
                    if (function->is_constexpr && witnessed.count(function)) {
                        ++strict->constant_only_functions;
                        if(static_members.count(function))++strict->static_member_constant_only_checks;
                        continue;
                    }
                    const uint32_t loc = function->body && function->body->body
                        ? function->body->body->location : kNoLocation;
                    strict->findings.push_back({"CXN0001","non-emitted checked function has no constant call witness",
                        loc==kNoLocation?path:unit.positions().file_of(loc),
                        loc==kNoLocation?0:unit.positions().line_of(loc),
                        loc==kNoLocation?0:unit.positions().column_of(loc),true});
                }
                if(!static_members.empty()) {
                    // One bounded pass over actual lowered bodies only for
                    // the new selected static-member proof. Match the exact
                    // caller/callee identity multiset, not a generic call count.
                    std::unordered_set<uint32_t> targets;
                    std::unordered_map<uint64_t,std::size_t> expected;
                    const auto fail_member=[&](const char* why){
                        strict->findings.push_back({"CXN0001",why,path,0,0,true});
                    };
                    for(const auto* fn:static_members) {
                        const auto it=emitted_symbols.find(fn);
                        if(it!=emitted_symbols.end())targets.insert(it->second);
                    }
                    for(const auto& call:static_member_calls) {
                        const auto from=emitted_entities.find(call.caller),to=emitted_symbols.find(call.callee);
                        if(from==emitted_entities.end()||to==emitted_symbols.end()||!targets.count(to->second)) {
                            fail_member("typed static member call lacks actual emitted caller/callee identity");continue;
                        }
                        ++expected[(uint64_t(from->second)<<32)|to->second];
                    }
                    const auto& program=lowering.program();
                    std::size_t budget=1u<<18;
                    for(const auto& [entity,index]:emitted_entities) {
                        if(index>=program.functions.size()||!program.functions[index].body) {
                            fail_member("static member audit lacks actual lowered function");continue;
                        }
                        const auto& body=*program.functions[index].body;
                        if(body.instructions.size()>budget) {
                            fail_member("static member lowered call audit work budget exceeded");break;
                        }
                        budget-=body.instructions.size();strict->static_member_lowir_work+=body.instructions.size();
                        for(const auto& ins:body.instructions)if(ins.op==lowir::Opcode::Call&&
                           ins.ops[0].kind==lowir::ValueKind::Symbol&&targets.count(ins.ops[0].index)) {
                            const auto key=(uint64_t(index)<<32)|ins.ops[0].index;
                            const auto it=expected.find(key);
                            if(it==expected.end()||!it->second) {
                                fail_member("actual lowered static member call lacks exact typed source edge");continue;
                            }
                            --it->second;++strict->static_member_lowir_calls;
                        }
                    }
                    for(const auto& [edge,count]:expected)if(count)
                        fail_member("typed static member call lacks exact actual lowered call");
                }
                for(const auto* fn:arithmetic_functions) {
                    if(undemanded_tests.contains(fn))continue;
                    const auto it=emitted_entities.find(fn);
                    if(!integer_functions||it==emitted_entities.end()||!integer_functions->try_emplace(it->second).second)
                        strict->findings.push_back({"CXN0001","typed integer rule function lacks unique emitted body",path,0,0,true});
                }
                std::unordered_map<const syntax::Expr*,const sema::FunctionEntity*> pending_integer;
                for(const auto& c:integer_candidates) {
                    if(const auto it=undemanded_tests.find(c.function);it!=undemanded_tests.end()) {
                        if(it->second!=c.expression||!it->second)
                            strict->findings.push_back({"CXN0001","unexpected arithmetic in unused inline enum body",path,0,0,true});
                        else it->second=nullptr;
                    } else if(!pending_integer.emplace(c.expression,c.function).second)
                        strict->findings.push_back({"CXN0001","duplicate typed integer operation candidate",path,0,0,true});
                }
                for(const auto& [fn,op]:undemanded_tests)if(op)
                    strict->findings.push_back({"CXN0001","unmatched unused inline enum test",path,0,0,true});
                // Exact source wide-record owner to actual lowered slot, only
                // for the independent enum member comparison identity below.
                struct EnumRecordOwner {
                    const sema::FunctionEntity* function;
                    const lower::ProgramLowering::ObjectSlotIdentity* slot=nullptr;
                };
                std::unordered_map<const sema::VariableEntity*,EnumRecordOwner> enum_record_owners;
                for(const auto& o:checked_objects)if(o.wide_record)
                    if(!enum_record_owners.emplace(o.variable,EnumRecordOwner{o.function}).second)
                        strict->findings.push_back({"CXN0001","duplicate checked record enum owner identity",path,0,0,true});
                if(!enum_record_owners.empty())for(const auto& o:object_slots) {
                    auto it=enum_record_owners.find(o.variable);
                    if(it==enum_record_owners.end())continue;
                    if(it->second.slot)
                        strict->findings.push_back({"CXN0001","duplicate lowered record enum owner slot",path,0,0,true});
                    else it->second.slot=&o;
                }
                struct MixedUnionOwner {
                    const sema::FunctionEntity* function;
                    const sema::DataMember* active;
                    const lower::ProgramLowering::ObjectSlotIdentity* slot=nullptr;
                };
                std::unordered_map<const sema::VariableEntity*,MixedUnionOwner> mixed_owners;
                for(const auto& o:checked_objects)if(o.mixed_union_active)
                    if(!mixed_owners.emplace(o.variable,MixedUnionOwner{o.function,o.mixed_union_active}).second)
                        strict->findings.push_back({"CXN0001","duplicate checked mixed union owner identity",path,0,0,true});
                if(!mixed_owners.empty())for(const auto& o:object_slots) {
                    auto it=mixed_owners.find(o.variable);
                    if(it==mixed_owners.end())continue;
                    if(it->second.slot)strict->findings.push_back({"CXN0001","duplicate lowered mixed union owner slot",path,0,0,true});
                    else it->second.slot=&o;
                }

                // The pending witness joins the source plan to actual
                // emitted function, object slots, typed comparisons and
                // the independent preoptimization transfer checker.
                cxc::gpu_compile::UnexpectedLocalLowirInput unexpected_input;
                const lower::ProgramLowering::ObjectSlotIdentity* unexpected_source_slot=nullptr;
                const lower::ProgramLowering::ObjectSlotIdentity* unexpected_destination_slot=nullptr;
                const auto unexpected_error=[&](const std::string& message) {
                    strict->findings.push_back({"CXN0001",message,path,0,0,true});
                };
                if(unexpected_plan) {
                    const auto& p=*unexpected_plan;
                    const auto fn=emitted_entities.find(p.function);
                    const auto& program=lowering.program();
                    bool ok=emitted.size()==1&&checked_functions.size()==1&&checked_functions[0]==p.function&&
                        fn!=emitted_entities.end()&&fn->second<program.functions.size()&&
                        program.functions[fn->second].body&&object_slots.size()==2&&
                        integer_operations.size()==2&&integer_candidates.size()==2&&
                        p.source&&p.destination&&p.source_initializer&&p.source_initializer->kind==syntax::ExprKind::BracedInit&&
                        p.parent&&p.parent->variable&&p.fields[0]&&p.fields[1]&&
                        p.fields[0]->variable&&p.fields[1]->variable;
                    if(ok)for(const auto& slot:object_slots) {
                        if(slot.body!=program.functions[fn->second].body.get()||slot.slot>=slot.body->slots.size()||
                           slot.body->slots[slot.slot].type!=lowir::Type::object(16,3)){ok=false;break;}
                        if(slot.variable==p.source&&!unexpected_source_slot)unexpected_source_slot=&slot;
                        else if(slot.variable==p.destination&&!unexpected_destination_slot)unexpected_destination_slot=&slot;
                        else {ok=false;break;}
                    }
                    ok=ok&&unexpected_source_slot&&unexpected_destination_slot&&
                       unexpected_source_slot->slot!=unexpected_destination_slot->slot;
                    if(ok) {
                        unexpected_input.source=unexpected_source_slot->slot;
                        unexpected_input.destination=unexpected_destination_slot->slot;
                        const auto& init=static_cast<const syntax::BracedInitList&>(*p.source_initializer);
                        const auto* record=sema::ClassOf(p.source->type);
                        const auto* owner=sema::ClassOf(p.destination->type);
                        const auto* en=p.fields[0]->variable->type&&
                            p.fields[0]->variable->type->kind==sema::TypeKind::Enum?
                            static_cast<const sema::EnumEntity*>(p.fields[0]->variable->type->entity):nullptr;
                        const auto* u=p.fields[1]->variable->type;
                        ok=init.elements.size==2&&record&&owner&&record->key==TokenKind::KW_STRUCT&&owner->key==TokenKind::KW_CLASS&&
                            record->layout==sema::FactState::Done&&owner->layout==sema::FactState::Done&&
                            record->size==16&&owner->size==16&&record->alignment==8&&owner->alignment==8&&
                            record->member_count==2&&owner->member_count==1&&owner->members==p.parent&&!p.parent->next&&
                            !p.parent->ordinal&&!p.parent->offset&&p.parent->access==sema::Access::Private&&
                            p.parent->variable->owner==owner->scope&&p.parent->variable->type->canonical==p.source->type->canonical&&
                            record->members==p.fields[0]&&p.fields[0]->next==p.fields[1]&&!p.fields[1]->next&&
                            !p.fields[0]->ordinal&&p.fields[1]->ordinal==1&&!p.fields[0]->offset&&p.fields[1]->offset==64&&
                            p.fields[0]->access==sema::Access::Public&&p.fields[1]->access==sema::Access::Public&&
                            en&&en->defined&&en->scoped&&en->fixed&&en->underlying&&
                            en->underlying->kind==sema::TypeKind::Fundamental&&
                            en->underlying->fundamental==FundamentalType::UnsignedChar&&
                            en->underlying->target==target_model::Target::Linux&&
                            u&&!u->cv&&u->kind==sema::TypeKind::Fundamental&&u->target==target_model::Target::Linux&&
                            u->fundamental==FundamentalType::UnsignedLongInt&&FundamentalTypeSize(u->fundamental,u->target)==8&&
                            lowering.storage_type(p.fields[0]->variable->type)==lowir::Type::scalar(lowir::TypeKind::U8)&&
                            lowering.storage_type(u)==lowir::Type::scalar(lowir::TypeKind::I64);
                        for(unsigned j=0;ok&&j<2;++j) {
                            const auto* initial=init.elements[j];
                            const auto* cmp=p.comparisons[j];
                            if(!initial||!initial->facts||!initial->facts->type||!cmp||cmp->kind!=syntax::ExprKind::Binary) {ok=false;break;}
                            const auto& b=static_cast<const syntax::BinaryExpr&>(*cmp);
                            const auto* rhs=b.right;
                            const auto* field=p.fields[j]->variable->type;
                            if(b.left!=p.leaves[j]||!rhs||!rhs->facts||!rhs->facts->type||
                               initial->facts->type->canonical!=field->canonical||rhs->facts->type->canonical!=field->canonical||
                               (b.op!=TokenKind::OP_EQ&&b.op!=TokenKind::OP_NE)) {ok=false;break;}
                            const auto literal_bits=[&](const syntax::Expr* x,uint64_t& bits) {
                                if(!x->facts||x->facts->category!=sema::ValueCategory::PRValue)return false;
                                if(j==0) {
                                    const auto* e=x->facts->entity;
                                    if(!e||e->kind!=sema::EntityKind::Enumerator||e->type->canonical!=field->canonical)return false;
                                    bits=static_cast<const sema::EnumeratorEntity*>(e)->value.bits;return bits<=UINT8_MAX;
                                }
                                if(x->kind!=syntax::ExprKind::Literal||x->facts->entity)return false;
                                const auto& literal=static_cast<const syntax::LiteralExpr&>(*x);
                                if(literal.floating||literal.imaginary||literal.bit_int||literal.has_string_value)return false;
                                bits=x->facts->value;return true;
                            };
                            if(!literal_bits(initial,unexpected_input.initial_bits[j])||
                               !literal_bits(rhs,unexpected_input.compare_bits[j])){ok=false;break;}
                            unexpected_input.predicates[j]=b.op==TokenKind::OP_EQ?lowir::ComparePredicate::Eq:lowir::ComparePredicate::Ne;
                            for(const auto& op:integer_operations)if(op.expression==cmp) {
                                if(unexpected_input.comparisons[j]!=lowir::kNoId||op.body!=unexpected_source_slot->body)ok=false;
                                else unexpected_input.comparisons[j]=op.instruction;
                            }
                        }
                    }
                    if(!ok)unexpected_error("unexpected local LowIR witness lacks exact typed owner/field/literal/slot identity");
                    else {
                        const auto proof=cxc::gpu_compile::check_unexpected_local_lowir(*unexpected_source_slot->body,unexpected_input);
                        if(!proof.accepted())unexpected_error(proof.error.empty()?"unexpected local LowIR transfer incomplete":proof.error);
                        else {
                            ++strict->unexpected_lowir_plans;
                            strict->unexpected_lowir_regions+=proof.regions;
                            strict->unexpected_lowir_loads+=proof.loads;strict->unexpected_lowir_stores+=proof.stores;
                            strict->unexpected_lowir_getter_reads+=proof.getter_reads;strict->unexpected_lowir_compares+=proof.compares;
                            const auto symbol=emitted_symbols.find(p.function);
                            if(symbol==emitted_symbols.end()||symbol->second>=program.symbols.size()||
                               unexpected_input.predicates[0]!=lowir::ComparePredicate::Ne||
                               unexpected_input.predicates[1]!=lowir::ComparePredicate::Ne)
                                unexpected_error("unexpected local machine contract lacks exact selected symbol/Ne identity");
                            else {
                                strict->unexpected_machine_symbol=symbol->second;
                                for(unsigned j=0;j<2;++j) {
                                    strict->unexpected_machine_initial[j]=unexpected_input.initial_bits[j];
                                    strict->unexpected_machine_compare[j]=unexpected_input.compare_bits[j];
                                }
                                for(unsigned j=0;j<3;++j)strict->unexpected_machine_returns[j]=p.return_bits[j];
                            }
                        }
                    }
                }
                std::unordered_map<uint32_t,std::unordered_set<lowir::InstId>> unique_integer;
                for(const auto& actual:integer_operations) {
                    const auto e=pending_integer.find(actual.expression);
                    const auto f=e==pending_integer.end()?emitted_entities.end():emitted_entities.find(e->second);
                    bool valid=integer_functions&&f!=emitted_entities.end()&&integer_functions->count(f->second)&&
                        f->second<lowering.program().functions.size()&&actual.body&&
                        actual.body==lowering.program().functions[f->second].body.get()&&
                        actual.instruction<actual.body->instructions.size()&&
                        unique_integer[f->second].insert(actual.instruction).second;
                    lowir::SlotId enum_record_slot=lowir::kNoId;
                    bool mixed_nested_enum=false;
                    if(valid){
                        const auto& ins=actual.body->instructions[actual.instruction];
                        const auto* src=actual.expression;
                        const auto wide=[](const sema::Type* t) {
                            return t&&t->kind==sema::TypeKind::Fundamental&&!(t->cv&~sema::kConst)&&
                                t->target==target_model::Target::Linux&&t->fundamental==FundamentalType::UnsignedLongInt&&
                                FundamentalTypeSize(t->fundamental,t->target)==8;
                        };
                        const auto signed_wide=[](const sema::Type* t) {
                            return t&&t->kind==sema::TypeKind::Fundamental&&!(t->cv&~sema::kConst)&&
                                t->target==target_model::Target::Linux&&t->fundamental==FundamentalType::LongInt&&
                                FundamentalTypeSize(t->fundamental,t->target)==8;
                        };
                        const auto effective=[](const syntax::Expr* e)->const sema::Type* {
                            if(!e||!e->facts)return nullptr;
                            const auto* c=e->facts->conversion;
                            return c&&c->form==sema::ConversionForm::Standard?c->result:e->facts->type;
                        };
                        // Independent typed source path and same real LowIR
                        // slot for the exact immutable active mixed alternative.
                        struct MixedOrigin {bool applies=false,valid=false,nested=false;lowir::SlotId slot=lowir::kNoId;};
                        const auto mixed_origin=[&]() -> MixedOrigin {
                            if(mixed_owners.empty()||!src||src->kind!=syntax::ExprKind::Binary)return {};
                            const auto& b=static_cast<const syntax::BinaryExpr&>(*src);
                            const auto bare=[](const syntax::Expr* x) {
                                while(x&&x->kind==syntax::ExprKind::Paren)x=static_cast<const syntax::ParenExpr*>(x)->inner;return x;
                            };
                            const auto* member=bare(b.left);
                            if(!member||member->kind!=syntax::ExprKind::Member||!member->facts||!member->facts->entity||
                               member->facts->entity->kind!=sema::EntityKind::Variable)return {};
                            const auto& m=static_cast<const syntax::MemberExpr&>(*member);const auto* base=bare(m.base);
                            const bool nested=base&&base->kind==syntax::ExprKind::Member;
                            const auto* root=nested?bare(static_cast<const syntax::MemberExpr*>(base)->base):base;
                            const auto* v=root&&root->kind==syntax::ExprKind::Id&&root->facts?root->facts->entity:nullptr;
                            if(!v||v->kind!=sema::EntityKind::Variable)return {};
                            const auto it=mixed_owners.find(static_cast<const sema::VariableEntity*>(v));
                            if(it==mixed_owners.end())return {};
                            MixedOrigin result{true,false,nested};
                            const auto* cls=sema::ClassOf(v->type);const auto* active=it->second.active;const auto* slot=it->second.slot;
                            const auto* field=static_cast<const sema::VariableEntity*>(member->facts->entity);
                            const auto* dm=field->data_member;
                            if(!active||!active->variable||!cls||!dm||dm->variable!=field||m.op!=TokenKind::OP_DOT||
                               !root->facts->type||root->facts->type->canonical!=v->type->canonical||root->facts->conversion||
                               root->facts->category!=sema::ValueCategory::LValue||v->type->cv||it->second.function!=e->second||
                               !slot||slot->body!=actual.body||slot->slot>=actual.body->slots.size()||
                               actual.body->slots[slot->slot].type!=lowir::Type::object(16,3)||cls->key!=TokenKind::KW_UNION||
                               cls->layout!=sema::FactState::Done||cls->size!=16||cls->alignment!=8||active->offset||
                               !field->type||!member->facts->type||member->facts->type->canonical!=field->type->canonical||
                               member->facts->category!=sema::ValueCategory::LValue||field->type->cv)return result;
                            uint64_t offset=0;
                            if(nested) {
                                const auto& p=static_cast<const syntax::MemberExpr&>(*base);
                                const auto* record=sema::ClassOf(active->variable->type);
                                if(p.op!=TokenKind::OP_DOT||!base->facts||base->facts->entity!=active->variable||
                                   !base->facts->type||base->facts->type->canonical!=active->variable->type->canonical||
                                   base->facts->conversion||base->facts->category!=sema::ValueCategory::LValue||
                                   active->ordinal!=1||!record||!record->scope||record->key!=TokenKind::KW_STRUCT||
                                   record->member_count!=2||!record->members||record->layout!=sema::FactState::Done||record->size!=16||record->alignment!=8||
                                   field->owner!=record->scope||dm->ordinal>1||dm->offset!=dm->ordinal*64||
                                   dm!=(dm->ordinal?record->members->next:record->members))return result;
                                offset=dm->offset/8;
                            } else if(active!=dm||active->ordinal||field->owner!=cls->scope||!wide(field->type))return result;
                            const auto storage=lowering.storage_type(field->type);
                            if(ins.op!=lowir::Opcode::Compare||ins.type!=storage||ins.flags||
                               (b.op!=TokenKind::OP_EQ&&b.op!=TokenKind::OP_NE)||!b.right||!b.right->facts)return result;
                            const auto literal=ins.ops[1];const auto& body=*actual.body;
                            if(!literal.is(lowir::ValueKind::Integer)||literal.index>=body.literals.size())return result;
                            const auto& bits=body.literals[literal.index];
                            if(bits.low!=b.right->facts->value)return result;
                            if(wide(field->type)) {
                                const auto* rhs=bare(b.right);
                                if(storage!=lowir::Type::scalar(lowir::TypeKind::I64)||
                                   !rhs||rhs->kind!=syntax::ExprKind::Literal||!rhs->facts||rhs->facts->entity||
                                   rhs->facts->category!=sema::ValueCategory::PRValue||!wide(rhs->facts->type)||
                                   !wide(effective(b.left))||!wide(effective(b.right))||
                                   effective(b.left)->unqualified->canonical!=effective(b.right)->unqualified->canonical||
                                   field->type->unqualified->canonical!=rhs->facts->type->unqualified->canonical||
                                   rhs->facts->value!=bits.low)return result;
                                const auto& source_literal=static_cast<const syntax::LiteralExpr&>(*rhs);
                                if(source_literal.floating||source_literal.imaginary||source_literal.bit_int||source_literal.has_string_value)
                                    return result;
                                // The actual 64-bit lowering builder sign-extends its
                                // width-neutral integer literal to both words. Verify
                                // that representation, not a zero high word for U64.
                                if(bits.high!=((bits.low>>63)?UINT64_MAX:uint64_t(0)))return result;
                            } else if(bits.high)return result;
                            const auto def=[&](lowir::Value value,lowir::Type type,lowir::Opcode opcode) {
                                if(!value.is(lowir::ValueKind::Temp)||value.index>=body.temps.size())return lowir::kNoId;
                                const auto& t=body.temps[value.index];
                                if(t.type!=type||t.def>=body.instructions.size())return lowir::kNoId;
                                const auto& i=body.instructions[t.def];
                                return i.op==opcode&&i.result==value.index?t.def:lowir::kNoId;
                            };
                            const auto ptr=lowir::Type::scalar(lowir::TypeKind::Ptr);
                            const auto load=def(ins.ops[0],storage,lowir::Opcode::Load);
                            if(load==lowir::kNoId)return result;
                            const auto& li=body.instructions[load];
                            if(li.type!=storage||(li.flags&~lowir::IF_TYPED)||li.extra_count||li.next!=actual.instruction||
                               li.ops[1].kind!=lowir::ValueKind::None||li.ops[2].kind!=lowir::ValueKind::None)return result;
                            const auto index=[&](lowir::Value input,uint64_t off,lowir::InstId next) {
                                const auto id=def(input,ptr,lowir::Opcode::Index);
                                if(id==lowir::kNoId)return id;
                                const auto& i=body.instructions[id];const auto v=i.ops[1];
                                if(i.type!=lowir::Type::scalar(lowir::TypeKind::I8)||i.sub!=ir_model::IPK_FIELD||
                                   i.index_bounds()!=lowir::IndexBounds::InBounds||i.flags||i.extra_count||i.next!=next||
                                   i.ops[2].kind!=lowir::ValueKind::None||!v.is(lowir::ValueKind::Integer)||
                                   v.index>=body.literals.size()||body.literals[v.index].high||body.literals[v.index].low!=off)return lowir::kNoId;
                                return id;
                            };
                            auto first=index(li.ops[0],offset,load);if(first==lowir::kNoId)return result;
                            if(nested){first=index(body.instructions[first].ops[0],0,first);if(first==lowir::kNoId)return result;}
                            const auto addr=def(body.instructions[first].ops[0],ptr,lowir::Opcode::Addr);
                            if(addr==lowir::kNoId)return result;
                            const auto& ad=body.instructions[addr];
                            if(!ad.ops[0].is(lowir::ValueKind::Slot)||ad.ops[0].index!=slot->slot||ad.next!=first||
                               ad.flags||ad.extra_count||ad.ops[1].kind!=lowir::ValueKind::None||ad.ops[2].kind!=lowir::ValueKind::None)return result;
                            result.valid=true;result.slot=slot->slot;return result;
                        }();
                        if(src&&src->facts&&src->facts->type&&src->kind==syntax::ExprKind::Cast&&
                           ins.op==lowir::Opcode::Convert) {
                            const auto& cast=static_cast<const syntax::CastExpr&>(*src);
                            const auto* operand=cast.operand;
                            const bool unsigned_cast=operand&&operand->facts&&wide(operand->facts->type)&&
                                src->facts->type->fundamental==FundamentalType::UnsignedInt&&ins.type==lowir::Type::scalar(lowir::TypeKind::U32);
                            const bool signed_cast=operand&&operand->facts&&signed_wide(operand->facts->type)&&
                                src->facts->type->fundamental==FundamentalType::Int&&ins.type==lowir::Type::scalar(lowir::TypeKind::I32);
                            valid=cast.cast==TokenKind::KW_STATIC_CAST&&(unsigned_cast||signed_cast)&&
                                FundamentalTypeSize(src->facts->type->fundamental,src->facts->type->target)==4&&
                                lowir::convert_source_type(ins)==lowir::Type::scalar(lowir::TypeKind::I64)&&
                                ins.sub==static_cast<uint8_t>(lowir::ConvertOp::Trunc)&&!ins.flags;
                        } else if(src&&src->facts&&signed_wide(src->facts->type)&&src->kind==syntax::ExprKind::Unary&&
                           ins.type==lowir::Type::scalar(lowir::TypeKind::I64)) {
                            const auto& u=static_cast<const syntax::UnaryExpr&>(*src);
                            valid=u.op==TokenKind::OP_MINUS&&signed_wide(effective(u.operand))&&ins.op==lowir::Opcode::Unary&&
                                ins.sub==static_cast<uint8_t>(lowir::UnaryOp::Neg)&&!ins.flags;
                        } else if(src&&src->facts&&src->facts->type&&src->kind==syntax::ExprKind::Binary&&
                           ins.type==lowir::Type::scalar(lowir::TypeKind::U8)) {
                            const auto& b=static_cast<const syntax::BinaryExpr&>(*src);
                            const auto* lhs=effective(b.left);const auto* rhs=effective(b.right);
                            const auto* enumerator=b.right&&b.right->facts?b.right->facts->entity:nullptr;
                            const auto* param=b.left&&b.left->facts?b.left->facts->entity:nullptr;
                            const auto literal=ins.ops[1];
                            // Retain the existing direct by-value enum parameter
                            // path; add only an exactly matched lexical wide-record
                            // enum member and its observed slot/field/load chain.
                            const bool param_lhs=param&&param->kind==sema::EntityKind::Parameter&&param->owner==e->second->scope;
                            const auto record_lhs=[&]() -> bool {
                                if(unexpected_plan&&actual.expression==unexpected_plan->comparisons[0]) {
                                    if(strict->unexpected_lowir_plans!=1||!unexpected_destination_slot||
                                       actual.instruction!=unexpected_input.comparisons[0])return false;
                                    enum_record_slot=unexpected_destination_slot->slot;mixed_nested_enum=true;return true;
                                }
                                if(mixed_origin.applies) {
                                    if(!mixed_origin.valid||!mixed_origin.nested)return false;
                                    enum_record_slot=mixed_origin.slot;mixed_nested_enum=true;return true;
                                }
                                if(!lhs||lhs->kind!=sema::TypeKind::Enum||!param||param->kind!=sema::EntityKind::Variable)return false;
                                const auto bare=[](const syntax::Expr* x) {
                                    while(x&&x->kind==syntax::ExprKind::Paren)x=static_cast<const syntax::ParenExpr*>(x)->inner;
                                    return x;
                                };
                                const auto* m=bare(b.left);
                                if(!m||m->kind!=syntax::ExprKind::Member||!m->facts||m->facts->entity!=param)return false;
                                const auto& member=static_cast<const syntax::MemberExpr&>(*m);
                                const auto* base=bare(member.base);
                                const auto* v=base&&base->kind==syntax::ExprKind::Id&&base->facts?base->facts->entity:nullptr;
                                if(member.op!=TokenKind::OP_DOT||!v||v->kind!=sema::EntityKind::Variable||!v->type||
                                   !base->facts->type||base->facts->category!=sema::ValueCategory::LValue||base->facts->conversion||
                                   base->facts->type->canonical!=v->type->canonical||v->type->cv)return false;
                                const auto* owner=static_cast<const sema::VariableEntity*>(v);
                                const auto found=enum_record_owners.find(owner);
                                if(found==enum_record_owners.end()||found->second.function!=e->second||!found->second.slot)return false;
                                const auto* slot=found->second.slot;
                                const auto* cls=sema::ClassOf(owner->type);
                                const auto* field=static_cast<const sema::VariableEntity*>(param);
                                const auto* record=field->data_member;
                                const auto* en=lhs->entity&&lhs->entity->kind==sema::EntityKind::Enum?
                                    static_cast<const sema::EnumEntity*>(lhs->entity):nullptr;
                                if(!cls||cls->key!=TokenKind::KW_STRUCT||!cls->scope||cls->member_count!=2||
                                   cls->layout!=sema::FactState::Done||cls->size!=16||cls->alignment!=8||
                                   !record||record!=cls->members||record->variable!=field||record->ordinal||record->offset||
                                   field->owner!=cls->scope||!field->type||field->type->canonical!=lhs->canonical||
                                   !en||!en->scoped||!en->fixed||!en->type||en->type->canonical!=lhs->canonical||
                                   !en->underlying||en->underlying->kind!=sema::TypeKind::Fundamental||
                                   en->underlying->fundamental!=FundamentalType::UnsignedChar||
                                   en->underlying->target!=target_model::Target::Linux||
                                   FundamentalTypeSize(en->underlying->fundamental,en->underlying->target)!=1||
                                   slot->body!=actual.body||slot->slot>=actual.body->slots.size()||
                                   actual.body->slots[slot->slot].type!=lowir::Type::object(16,3))return false;
                                // Actual observed sequence is Addr slot → byte
                                // Index FIELD (offset zero) → full Load U8 →
                                // Compare U8. No arbitrary pointer/read matching.
                                const auto& body=*actual.body;
                                const auto definition=[&](lowir::Value value,lowir::TypeKind kind,lowir::Opcode opcode) {
                                    if(!value.is(lowir::ValueKind::Temp)||value.index>=body.temps.size())return lowir::kNoId;
                                    const auto& temp=body.temps[value.index];
                                    if(temp.type!=lowir::Type::scalar(kind)||temp.def>=body.instructions.size())return lowir::kNoId;
                                    const auto& op=body.instructions[temp.def];
                                    return op.op==opcode&&op.result==value.index?temp.def:lowir::kNoId;
                                };
                                const auto load_id=definition(ins.ops[0],lowir::TypeKind::U8,lowir::Opcode::Load);
                                if(load_id==lowir::kNoId)return false;
                                const auto& load=body.instructions[load_id];
                                if(load.type!=lowir::Type::scalar(lowir::TypeKind::U8)||(load.flags&~lowir::IF_TYPED)||load.extra_count||
                                   load.ops[1].kind!=lowir::ValueKind::None||load.ops[2].kind!=lowir::ValueKind::None)return false;
                                const auto index_id=definition(load.ops[0],lowir::TypeKind::Ptr,lowir::Opcode::Index);
                                if(index_id==lowir::kNoId)return false;
                                const auto& index=body.instructions[index_id];const auto offset=index.ops[1];
                                if(index.type!=lowir::Type::scalar(lowir::TypeKind::I8)||index.sub!=ir_model::IPK_FIELD||
                                   index.index_bounds()!=lowir::IndexBounds::InBounds||index.flags||index.extra_count||
                                   index.ops[2].kind!=lowir::ValueKind::None||!offset.is(lowir::ValueKind::Integer)||
                                   offset.index>=body.literals.size()||body.literals[offset.index].high||body.literals[offset.index].low)return false;
                                const auto addr_id=definition(index.ops[0],lowir::TypeKind::Ptr,lowir::Opcode::Addr);
                                if(addr_id==lowir::kNoId)return false;
                                const auto& addr=body.instructions[addr_id];
                                if(!addr.ops[0].is(lowir::ValueKind::Slot)||addr.ops[0].index!=slot->slot||addr.flags||addr.extra_count||
                                   addr.ops[1].kind!=lowir::ValueKind::None||addr.ops[2].kind!=lowir::ValueKind::None)return false;
                                enum_record_slot=slot->slot;return true;
                            };
                            valid=lhs&&rhs&&lhs->kind==sema::TypeKind::Enum&&rhs->kind==sema::TypeKind::Enum&&
                                lhs->canonical==rhs->canonical&&(param_lhs||record_lhs())&&enumerator&&enumerator->kind==sema::EntityKind::Enumerator&&
                                enumerator->type->canonical==lhs->canonical&&
                                (b.op==TokenKind::OP_EQ||b.op==TokenKind::OP_NE||(param_lhs&&b.op==TokenKind::OP_LE))&&
                                src->facts->type->fundamental==FundamentalType::Bool&&ins.op==lowir::Opcode::Compare&&!ins.flags&&
                                ins.sub==uint8_t(b.op==TokenKind::OP_EQ?lowir::ComparePredicate::Eq:
                                    b.op==TokenKind::OP_NE?lowir::ComparePredicate::Ne:lowir::ComparePredicate::Ule)&&
                                literal.is(lowir::ValueKind::Integer)&&literal.index<actual.body->literals.size()&&
                                !actual.body->literals[literal.index].high&&
                                actual.body->literals[literal.index].low==static_cast<const sema::EnumeratorEntity*>(enumerator)->value.bits;
                        } else if(src&&src->facts&&src->facts->type&&ins.type==lowir::Type::scalar(lowir::TypeKind::I64)&&
                           src->kind==syntax::ExprKind::Binary) {
                            const auto& b=static_cast<const syntax::BinaryExpr&>(*src);
                            const auto* lhs=effective(b.left);const auto* rhs=effective(b.right);
                            const bool signed_cmp=signed_wide(lhs)&&signed_wide(rhs)&&lhs->unqualified->canonical==rhs->unqualified->canonical&&!ins.flags;
                            valid=wide(lhs)&&wide(rhs)&&lhs->unqualified->canonical==rhs->unqualified->canonical&&!ins.flags&&
                                (!mixed_origin.applies||mixed_origin.valid)&&
                                (!unexpected_plan||actual.expression!=unexpected_plan->comparisons[1]||
                                 (strict->unexpected_lowir_plans==1&&actual.instruction==unexpected_input.comparisons[1]));
                            if(signed_cmp) {
                                using C=lowir::ComparePredicate;C expected=C::Eq;bool known=true;
                                switch(b.op) {case TokenKind::OP_LT:expected=C::Lt;break;case TokenKind::OP_LE:expected=C::Le;break;
                                case TokenKind::OP_GT:expected=C::Gt;break;case TokenKind::OP_GE:expected=C::Ge;break;default:known=false;break;}
                                valid=known&&src->facts->type->fundamental==FundamentalType::Bool&&ins.op==lowir::Opcode::Compare&&ins.sub==static_cast<uint8_t>(expected);
                            } else if(valid&&(b.op==TokenKind::OP_MINUS||b.op==TokenKind::OP_PLUS))
                                valid=wide(src->facts->type)&&ins.op==lowir::Opcode::Binary&&ins.sub==static_cast<uint8_t>(
                                    b.op==TokenKind::OP_MINUS?lowir::BinaryOp::Sub:lowir::BinaryOp::Add);
                            else if(valid) {
                                using C=lowir::ComparePredicate;C expected=C::Eq;bool known=true;
                                switch(b.op) {
                                case TokenKind::OP_EQ:expected=C::Eq;break;case TokenKind::OP_NE:expected=C::Ne;break;
                                case TokenKind::OP_LT:expected=C::Ult;break;case TokenKind::OP_LE:expected=C::Ule;break;
                                case TokenKind::OP_GT:expected=C::Ugt;break;case TokenKind::OP_GE:expected=C::Uge;break;
                                default:known=false;break;
                                }
                                valid=known&&src->facts->type->fundamental==FundamentalType::Bool&&
                                    ins.op==lowir::Opcode::Compare&&ins.sub==static_cast<uint8_t>(expected);
                            }
                        } else {
                        valid=src&&src->facts&&src->facts->type&&ins.type==lowering.storage_type(src->facts->type)&&
                            (ins.type.kind()==lowir::TypeKind::I32||ins.type.kind()==lowir::TypeKind::U32);
                        if(valid&&src->kind==syntax::ExprKind::Binary){
                            using B=lowir::BinaryOp;
                            const auto op=static_cast<const syntax::BinaryExpr&>(*src).op;
                            const bool u=ins.type.kind()==lowir::TypeKind::U32;
                            B expected=B::Add;bool known=true;
                            switch(op){
                            case TokenKind::OP_PLUS:expected=B::Add;break;case TokenKind::OP_MINUS:expected=B::Sub;break;
                            case TokenKind::OP_STAR:expected=B::Mul;break;case TokenKind::OP_DIV:expected=u?B::UDiv:B::Div;break;
                            case TokenKind::OP_MOD:expected=u?B::UMod:B::Mod;break;
                            case TokenKind::OP_AMP:expected=B::And;break;case TokenKind::OP_BOR:expected=B::Or;break;
                            case TokenKind::OP_XOR:expected=B::Xor;break;case TokenKind::OP_LSHIFT:expected=B::Shl;break;
                            case TokenKind::OP_RSHIFT:expected=u?B::UShr:B::Shr;break;default:known=false;break;
                            }
                            valid=known&&ins.op==lowir::Opcode::Binary&&ins.sub==static_cast<uint8_t>(expected);
                        }else if(valid&&src->kind==syntax::ExprKind::Unary){
                            const auto op=static_cast<const syntax::UnaryExpr&>(*src).op;
                            valid=ins.op==lowir::Opcode::Unary&&((op==TokenKind::OP_MINUS&&ins.sub==static_cast<uint8_t>(lowir::UnaryOp::Neg))||
                                 (op==TokenKind::OP_COMPL&&ins.sub==static_cast<uint8_t>(lowir::UnaryOp::BitNot)));
                        }else valid=false;
                        }
                    }
                    if(!valid)strict->findings.push_back({"CXN0001","typed integer operation differs from actual lowered identity",path,0,0,true});
                    else {integer_functions->at(f->second).push_back({actual.instruction,enum_record_slot,mixed_nested_enum});pending_integer.erase(e);}
                }
                for(const auto& [expr,fn]:pending_integer)if(expr) {
                    const auto loc=expr->location;
                    strict->findings.push_back({"CXN0001","integer operation has no actual physical rule witness",unit.positions().file_of(loc),
                        unit.positions().line_of(loc),unit.positions().column_of(loc),true});
                }
                // Join exact source local object identities with the actual
                // lowered slot and owning runtime body, while the graph lives.
                const auto& program=lowering.program();
                std::unordered_map<const sema::VariableEntity*,const sema::FunctionEntity*> objects;
                std::unordered_set<const sema::VariableEntity*> wide_record_objects;
                auto object_error=[&](const char* reason) {
                    strict->findings.push_back({"CXN0001",reason,path,0,0,true});
                };
                for(const auto* v:unmaterialized_constants)
                    if(lowering.existing_variable_symbol(v)!=lowir::kNoId)
                        object_error("declaration-only numeric trait acquired a physical symbol");
                for(const auto* v:boolean_members)
                    if(!strict_boolean_initializer(program,lowering.existing_variable_symbol(v),v->value.bits,*strict))
                        object_error("static Boolean member lost its concrete LowIR value");
                for(const auto& c:ordering_values)
                    if(!strict_tag_initializer(program,lowering.existing_variable_symbol(c.variable),*strict,&c.bits))
                        object_error("comparison value lacks its exact signed-byte LowIR initializer");
                for(const auto* v:inline_tags)
                    if(!strict_tag_initializer(program,lowering.existing_variable_symbol(v),*strict))
                        object_error("inline tag lacks the checked empty read-only LowIR initializer");
                for(const auto* v:value_only_constants) {
                    if(!v||!v->type||v->type->kind!=sema::TypeKind::Fundamental||v->type->cv!=sema::kConst) {
                        object_error("value-only constant lacks an exact source type");continue;
                    }
                    const auto id=lowering.existing_variable_symbol(v);
                    const auto kind=v->type->fundamental;
                    if(!v->is_inline&&kind==FundamentalType::UnsignedInt) {
                        if(v->type->target!=target_model::Target::Linux||v->value.bits>UINT32_MAX||
                           FundamentalTypeSize(kind,v->type->target)!=4||
                           !strict_constant_initializer(program,id,true,uint32_t(v->value.bits),*strict,true))
                            object_error("local unsigned value lacks its exact read-only LowIR initializer");
                    } else if(!v->is_inline||kind==FundamentalType::UnsignedLongInt) {
                        if(kind!=FundamentalType::UnsignedLongInt||v->type->target!=target_model::Target::Linux||
                           FundamentalTypeSize(kind,v->type->target)!=8||
                           !strict_word_initializer(program,id,v->value.bits,*strict,
                               v->is_inline?StrictWord::InlineExtent:StrictWord::LocalMask))
                            object_error(v->is_inline?"inline extent lacks its checked read-only LowIR initializer":
                                                      "private mask lacks the checked read-only LowIR initializer");
                    } else if((kind!=FundamentalType::Int&&kind!=FundamentalType::UnsignedInt)||
                              !strict_constant_initializer(program,id,kind==FundamentalType::UnsignedInt,
                                                           uint32_t(v->value.bits),*strict))
                        object_error("inline constant lacks the checked read-only LowIR initializer");
                }
                for(const auto& tls:checked_tls) {
                    const auto sym=lowering.existing_variable_symbol(tls.variable);
                    if(sym>=program.symbols.size()) {object_error("checked private TLS identity has no actual LowIR symbol");continue;}
                    const auto& symbol=program.symbols[sym];
                    if(symbol.kind!=lowir::SymbolKind::GlobalDefinition||symbol.detail>=program.globals.size()||
                       symbol.metadata.storage!=ir_model::GSM_THREAD_LOCAL||symbol.metadata.binding!=ir_model::SBM_INTERNAL||
                       symbol.metadata.tls_for!=lowir::kNoId) {object_error("actual TLS storage has no exact private definition");continue;}
                    const auto& g=program.globals[symbol.detail];
                    if(!g.typed||g.type!=lowir::Type::scalar(tls.unsigned_value?lowir::TypeKind::U32:lowir::TypeKind::I32)||
                       !((g.init==lowir::GlobalInit::Zero&&!tls.initial_bits)||
                         (g.init==lowir::GlobalInit::Constant&&g.constant.kind==lowir::ValueKind::Integer&&
                          uint32_t(g.constant.bits.low)==tls.initial_bits))) {
                        object_error("actual TLS initializer differs from checked literal scalar");continue;
                    }
                    const auto n=symbol.metadata.object?symbol.metadata.object:symbol.name;
                    if(!n||n>=program.names.size()) {object_error("actual TLS has no object spelling");continue;}
                    strict->tls_identities.push_back({sym,tls.initial_bits,tls.unsigned_value,program.spelling(n),tls.reads,tls.writes});
                    ++strict->tls_declaration_checks;strict->tls_read_checks+=tls.reads;strict->tls_write_checks+=tls.writes;
                }
                const sema::NativeStrictObjectIdentity* empty_local=nullptr;
                for(const auto& o:checked_objects) {
                    if(o.empty_init!=sema::NativeStrictEmptyInit::None) {
                        if(empty_local||o.wide_record||o.mixed_union_active||!o.variable||!o.function||
                           (o.empty_init!=sema::NativeStrictEmptyInit::Default&&o.empty_init!=sema::NativeStrictEmptyInit::Value))
                            object_error("ambiguous checked empty local identity");
                        empty_local=&o;
                        ++strict->empty_storage_lifetimes;
                    }
                    if(!objects.emplace(o.variable,o.function).second) object_error("duplicate checked object identity");
                    if(o.wide_record)wide_record_objects.insert(o.variable);
                }
                std::unordered_map<const sema::VariableEntity*,const lower::ProgramLowering::ObjectSlotIdentity*> loan_slots,view_slots;
                std::unordered_set<const sema::VariableEntity*> view_owners;
                for(const auto& call:array_view_calls)view_owners.insert(call.owner);
                std::size_t provisional_cells=0;
                for(const auto& o:object_slots) {
                    if(byte_source) {
                        auto& locals=byte_source->locals;
                        const auto it=locals.find(o.variable);
                        if(it==locals.end()||it->second.body!=o.body||it->second.slot!=o.slot)
                            object_error("byte local differs from its exact initializer destination");
                        else locals.erase(it);
                        continue;
                    }
                    if(invocation.provisional_runtime&&o.variable==provisional_source.private_cell) {
                        const auto f=emitted_entities.find(provisional_source.function);
                        const auto sym=emitted_symbols.find(provisional_source.function);
                        const auto alloc=lowering.existing_function_symbol(provisional_source.allocate);
                        const auto free=lowering.existing_function_symbol(provisional_source.release);
                        if(++provisional_cells!=1||f==emitted_entities.end()||sym==emitted_symbols.end()||
                           alloc>=program.symbols.size()||free>=program.symbols.size()||!o.body||
                           f->second>=program.functions.size()||program.functions[f->second].body.get()!=o.body||
                           o.slot>=o.body->slots.size()||o.body->slots[o.slot].type!=lowir::Type::pointer(8)) {
                            object_error("provisional allocation lacks exact actual source cell and lowered call identities");continue;
                        }
                        strict->provisional_allocation={sym->second,alloc,free,o.slot};
                        strict->provisional_function_index=f->second;
                        strict->provisional_extent=provisional_source.extent;
                        continue;
                    }
                    if(selected_loan_slots.count(o.variable)) {
                        if(!loan_slots.emplace(o.variable,&o).second)object_error("duplicate physical lexical loan slot identity");
                        continue;
                    }
                    const auto it=objects.find(o.variable);
                    if(it==objects.end()) {object_error("lowered object has no checked source owner");continue;}
                    const auto e=emitted_entities.find(it->second);
                    if(e==emitted_entities.end() || e->second>=program.functions.size() ||
                       program.functions[e->second].body.get()!=o.body || !o.body ||
                       o.slot>=o.body->slots.size() || !strict_objects) {
                        object_error("object slot does not belong to the checked runtime body");continue;
                    }
                    const auto physical=o.body->slots[o.slot].type;
                    const auto* source_type=o.variable->type;
                    if(source_type && source_type->kind==sema::TypeKind::Array) {
                        const auto* element=source_type->element;
                        const uint64_t extent=source_type->bound;
                        const uint64_t width=element && element->kind==sema::TypeKind::Fundamental ?
                            FundamentalTypeSize(element->fundamental,element->target):0;
                        const bool byte=element && element->kind==sema::TypeKind::Fundamental &&
                            element->fundamental==FundamentalType::UnsignedChar && width==1;
                        const bool word=element && element->kind==sema::TypeKind::Fundamental &&
                            (element->fundamental==FundamentalType::Int ||
                             element->fundamental==FundamentalType::UnsignedInt) && width==4;
                        const unsigned actual_alignment=(extent*width>=16)?4:(byte?0:2);
                        if(extent==0 || extent>64 || (!byte && !word) || !element || element->cv ||
                           source_type->runtime_array() || !physical.is_object() ||
                           physical.bytes!=extent*width || physical.align_log2!=actual_alignment) {
                            object_error("lowered array storage disagrees with checked bounded element layout");continue;
                        }
                        const auto storage=lowering.storage_type(element);
                        if(!storage.is_integer() || (byte && storage!=lowir::Type::scalar(lowir::TypeKind::U8)) ||
                           (word && storage!=lowir::Type::scalar(element->fundamental==FundamentalType::Int ?
                               lowir::TypeKind::I32:lowir::TypeKind::U32))) {
                            object_error("lowered array element is not a closed exact-width scalar region");continue;
                        }
                        auto& dest=(*strict_objects)[e->second].fields;
                        for(uint64_t i=0;i<extent;++i)
                            dest.push_back({o.slot,i*width,storage,"<fixed-array-element>",true});
                        strict->array_physical_regions+=extent;
                        if(byte)strict->byte_physical_regions+=extent;
                        if(view_owners.count(o.variable)&&(!byte||extent!=4||!view_slots.emplace(o.variable,&o).second))
                            object_error("readonly byte view owner lacks distinct exact four-cell source region");
                        objects.erase(it);
                        continue;
                    }
                    const auto* cls=sema::ClassOf(o.variable->type);
                    if(!cls || cls->layout!=sema::FactState::Done || !physical.is_object() ||
                       physical.bytes!=cls->size || physical.align_log2>=64 ||
                       (uint64_t(1)<<physical.align_log2)!=cls->alignment) {
                        object_error("lowered object storage disagrees with checked class layout");continue;
                    }
                    auto& dest=(*strict_objects)[e->second].fields;
                    if(empty_local&&o.variable==empty_local->variable) {
                        auto& storage=(*strict_objects)[e->second].empty;
                        const auto* ctor=o.variable->constructor;
                        if(storage.slot!=lowir::kNoId||physical!=lowir::Type::object(1,0)||!cls->empty||
                           cls->bases||cls->members||cls->base_count||cls->member_count||cls->dynamic||
                           cls->polymorphic||!ctor||ctor!=cls->default_constructor||!ctor->trivial||
                           !ctor->defaulted||!cls->destructor||!cls->destructor->trivial||
                           lowering.has_function_entry(ctor)||lowering.has_function_entry(cls->destructor)) {
                            object_error("empty local has storage or lifetime effects");continue;
                        }
                        storage={o.slot,empty_local->empty_init==sema::NativeStrictEmptyInit::Value};
                        objects.erase(it);
                        continue;
                    }
                    if(unexpected_plan&&o.variable==unexpected_plan->destination) {
                        const auto& p=*unexpected_plan;
                        if(strict->unexpected_lowir_plans!=1||!unexpected_destination_slot||
                           unexpected_destination_slot!=&o||physical!=lowir::Type::object(16,3)||
                           cls->members!=p.parent||!p.fields[0]||!p.fields[1]) {
                            object_error("unexpected local physical owner lacks exact transfer witness");continue;
                        }
                        // Only the independently witnessed nested scalar
                        // cells, never the full private record/padding.
                        dest.push_back({o.slot,0,lowir::Type::scalar(lowir::TypeKind::U8),
                            p.fields[0]->variable->name->spelling,false,true});
                        dest.push_back({o.slot,8,lowir::Type::scalar(lowir::TypeKind::I64),
                            p.fields[1]->variable->name->spelling,false,true});
                        objects.erase(it);continue;
                    }
                    const auto mixed=mixed_owners.find(o.variable);
                    if(mixed!=mixed_owners.end()) {
                        // Re-establish actual active-alternative layout from
                        // source identities and physical slot. ONLY active
                        // disjoint scalar cells, not overlapping union facts.
                        const auto* active=mixed->second.active;
                        const auto* f=cls->templ;
                        const auto* value=cls->members;const auto* error=value?value->next:nullptr;
                        const auto wide=[](const sema::Type* t) {
                            return t&&t->kind==sema::TypeKind::Fundamental&&!t->cv&&
                                t->fundamental==FundamentalType::UnsignedLongInt&&t->target==target_model::Target::Linux&&
                                FundamentalTypeSize(t->fundamental,t->target)==8;
                        };
                        const auto i64=lowir::Type::scalar(lowir::TypeKind::I64),u8=lowir::Type::scalar(lowir::TypeKind::U8);
                        bool ok=cls->key==TokenKind::KW_UNION&&physical==lowir::Type::object(16,3)&&cls->member_count==2&&
                            value&&error&&!error->next&&(active==value||active==error)&&f&&f->argument_count==2&&f->arguments&&
                            value->variable&&error->variable&&value->variable->name&&error->variable->name&&
                            value->variable->type&&error->variable->type&&f->arguments[0]&&f->arguments[1]&&
                            value->variable->type->canonical==f->arguments[0]->canonical&&error->variable->type->canonical==f->arguments[1]->canonical&&
                            !value->ordinal&&error->ordinal==1&&!value->offset&&!error->offset&&wide(value->variable->type)&&
                            lowering.storage_type(value->variable->type)==i64;
                        const auto* record=ok?sema::ClassOf(error->variable->type):nullptr;
                        const auto* kind=record?record->members:nullptr;const auto* index=kind?kind->next:nullptr;
                        const auto* kt=kind&&kind->variable?kind->variable->type:nullptr;
                        const auto* en=kt&&kt->kind==sema::TypeKind::Enum&&kt->entity&&kt->entity->kind==sema::EntityKind::Enum?
                            static_cast<const sema::EnumEntity*>(kt->entity):nullptr;
                        ok=ok&&record&&record->key==TokenKind::KW_STRUCT&&record->layout==sema::FactState::Done&&
                           record->size==16&&record->alignment==8&&record->member_count==2&&kind&&index&&!index->next&&
                           !kind->ordinal&&index->ordinal==1&&!kind->offset&&index->offset==64&&kind->variable->name&&
                           index->variable&&index->variable->name&&wide(index->variable->type)&&
                           en&&en->defined&&en->scoped&&en->fixed&&!kt->cv&&en->type&&kt->canonical==en->type->canonical&&
                           en->underlying&&en->underlying->kind==sema::TypeKind::Fundamental&&
                           en->underlying->fundamental==FundamentalType::UnsignedChar&&
                           en->underlying->target==target_model::Target::Linux&&FundamentalTypeSize(en->underlying->fundamental,en->underlying->target)==1&&
                           lowering.storage_type(kt)==u8&&lowering.storage_type(index->variable->type)==i64;
                        if(!ok){object_error("mixed active union disagrees with exact actual local layout");continue;}
                        if(active==value) {
                            dest.push_back({o.slot,0,i64,value->variable->name->spelling});
                            ++strict->mixed_union_value_regions;
                        }else {
                            dest.push_back({o.slot,0,u8,kind->variable->name->spelling,false,true});
                            dest.push_back({o.slot,8,i64,index->variable->name->spelling,false,true});
                            ++strict->mixed_union_error_enum_regions;++strict->mixed_union_error_u64_regions;
                        }
                        objects.erase(it);continue;
                    }
                    if(wide_record_objects.contains(o.variable)) {
                        // Independent physical check of only the exact source
                        // marked shape. No generic enum/64-bit region bypass.
                        const bool pair=cls->member_count==2&&physical.bytes==16;
                        const bool four=cls->member_count==4&&physical.bytes==32;
                        bool valid=cls->key==TokenKind::KW_STRUCT&&physical.align_log2==3&&(pair||four);
                        std::vector<cxc::gpu_compile::LowirObjectFieldRegion> fields;
                        std::size_t enum_regions=0,u64_regions=0;
                        uint64_t i=0;
                        for(const auto* field=cls->members;valid&&field;field=field->next,++i) {
                            const auto* m=field->variable;const auto* t=m?m->type:nullptr;
                            if(i>=cls->member_count||field->ordinal!=i||field->offset!=64*i||!m||!m->name||!t||t->cv) {valid=false;break;}
                            const bool expect_enum=pair&&i==0;
                            const auto storage=lowering.storage_type(t);
                            if(expect_enum) {
                                const auto* en=t->kind==sema::TypeKind::Enum&&t->entity&&t->entity->kind==sema::EntityKind::Enum?
                                    static_cast<const sema::EnumEntity*>(t->entity):nullptr;
                                if(!en||!en->defined||!en->scoped||!en->fixed||!en->underlying||
                                   t->canonical!=en->type->canonical||en->underlying->kind!=sema::TypeKind::Fundamental||
                                   en->underlying->fundamental!=FundamentalType::UnsignedChar||
                                   en->underlying->target!=target_model::Target::Linux||
                                   FundamentalTypeSize(en->underlying->fundamental,en->underlying->target)!=1||
                                   storage!=lowir::Type::scalar(lowir::TypeKind::U8)) {valid=false;break;}
                                ++enum_regions;
                            } else {
                                if(t->kind!=sema::TypeKind::Fundamental||t->fundamental!=FundamentalType::UnsignedLongInt||
                                   t->target!=target_model::Target::Linux||FundamentalTypeSize(t->fundamental,t->target)!=8||
                                   storage!=lowir::Type::scalar(lowir::TypeKind::I64)) {valid=false;break;}
                                ++u64_regions;
                            }
                            fields.push_back({o.slot,field->offset/8,storage,m->name->spelling});
                        }
                        if(!valid||i!=cls->member_count||enum_regions!=(pair?1:0)||u64_regions!=(pair?1:4)) {
                            object_error("checked wide record disagrees with exact enum/U64 physical regions");continue;
                        }
                        dest.insert(dest.end(),fields.begin(),fields.end());
                        strict->wide_record_enum_regions+=enum_regions;strict->wide_record_u64_regions+=u64_regions;
                        objects.erase(it);continue;
                    }
                    const bool union_storage=cls->key==TokenKind::KW_UNION;
                    const auto* first=cls->members;
                    bool valid_union=union_storage && first && first->variable && first->variable->type;
                    for(const auto* field=cls->members;field;field=field->next) {
                        const auto* member=field->variable;
                        if(!member || !member->type || member->type->kind!=sema::TypeKind::Fundamental ||
                           field->offset%8 || !member->name) {
                            valid_union=false;object_error("checked member lacks exact physical scalar region");break;
                        }
                        const auto storage=lowering.storage_type(member->type);
                        if(union_storage) {
                            // The source active-member proof is independent
                            // of physical initialization. Exactly one region
                            // covers all equal-typed alternatives at offset 0.
                            if(!valid_union || member->type->canonical!=first->variable->type->canonical ||
                               field->offset || !storage.is_integer() ||
                               storage!=lowering.storage_type(first->variable->type) ||
                               FundamentalTypeSize(member->type->fundamental,member->type->target)!=physical.bytes) {
                                valid_union=false;object_error("union alternative disagrees with exact closed physical scalar region");break;
                            }
                        } else dest.push_back({o.slot,field->offset/8,storage,member->name->spelling});
                    }
                    if(union_storage&&valid_union) {
                        dest.push_back({o.slot,0,lowering.storage_type(first->variable->type),"<active-union-storage>"});
                        ++strict->union_physical_regions;
                    }
                    objects.erase(it);
                }
                if(byte_source&&!byte_source->locals.empty())
                    object_error("byte local lost its lowering slot");
                if(invocation.provisional_runtime&&provisional_cells!=1)
                    object_error("provisional allocation did not lower one checked private lexical cell");
                for(const auto& call:array_view_calls) {
                    const auto f=emitted_entities.find(call.caller),from=emitted_symbols.find(call.caller),to=emitted_symbols.find(call.callee);
                    const auto o=view_slots.find(call.owner);
                    if(f==emitted_entities.end()||from==emitted_symbols.end()||to==emitted_symbols.end()||
                       !array_view_entities.count(call.callee)||o==view_slots.end()||f->second>=program.functions.size()||
                       !o->second->body||program.functions[f->second].body.get()!=o->second->body||
                       o->second->slot>=o->second->body->slots.size()||o->second->body->slots[o->second->slot].type!=lowir::Type::object(4,0)) {
                        object_error("readonly byte view call lacks exact actual typed caller/callee/local array slot");continue;
                    }
                    strict->array_view_calls.push_back({from->second,to->second,o->second->slot});
                }
                for(const auto& read:array_view_reads) {
                    const auto f=emitted_symbols.find(read.function);
                    if(f==emitted_symbols.end()||!array_view_entities.count(read.function)||read.offset>=4) {
                        object_error("readonly byte view read lacks exact actual source function and byte offset");continue;
                    }
                    strict->array_view_reads.emplace_back(f->second,read.offset);
                }
                for(const auto& call:mutable_bool_calls) {
                    const auto f=emitted_entities.find(call.caller),from=emitted_symbols.find(call.caller),to=emitted_symbols.find(call.callee);
                    const auto o=loan_slots.find(call.owner);
                    if(f==emitted_entities.end()||from==emitted_symbols.end()||to==emitted_symbols.end()||
                       !mutable_bool_entities.count(call.callee)||o==loan_slots.end()||
                       f->second>=program.functions.size()||!o->second->body||
                       program.functions[f->second].body.get()!=o->second->body||
                       o->second->slot>=o->second->body->slots.size()||
                       o->second->body->slots[o->second->slot].type!=lowir::Type::scalar(lowir::TypeKind::U8)) {
                        object_error("mutable bool call lacks actual typed caller/callee/local owner slot");continue;
                    }
                    strict->mutable_bool_calls.push_back({from->second,to->second,o->second->slot});
                }
                for(const auto& loan:mutable_references) {
                    const auto f=emitted_entities.find(loan.function);
                    const auto r=loan_slots.find(loan.reference),o=loan_slots.find(loan.owner);
                    if(!mutable_regions||f==emitted_entities.end()||r==loan_slots.end()||o==loan_slots.end()||
                       !r->second->body||r->second->body!=o->second->body||
                       f->second>=program.functions.size()||program.functions[f->second].body.get()!=r->second->body) {
                        object_error("checked lexical loan lacks actual owner/reference slots");continue;
                    }
                    const auto& body=*r->second->body;
                    const auto ref=r->second->slot,owner=o->second->slot;
                    if(ref>=body.slots.size()||owner>=body.slots.size()||
                       body.slots[ref].type!=lowir::Type::pointer(8)||
                       !loan.reference->type||loan.reference->type->kind!=sema::TypeKind::LValueReference||
                       loan.reference->type->element->cv||
                       !loan.owner->type||loan.owner->type->canonical!=loan.reference->type->element->canonical||
                       lowering.storage_type(loan.owner->type)!=body.slots[owner].type||
                       !body.slots[owner].type.is_integer()||
                       !(*mutable_regions)[f->second].emplace(ref,owner).second) {
                        object_error("checked lexical loan differs from actual physical typed slots");
                    }
                }
                for(const auto& o:objects)
                    if(emitted_entities.count(o.second)) object_error("checked runtime object has no lowered slot");
                if(strict_objects)
                    for(auto& [index,regions]:*strict_objects)
                        std::sort(regions.fields.begin(),regions.fields.end(),[](const auto& a,const auto& b){
                            return std::make_pair(a.slot,a.byte_offset)<std::make_pair(b.slot,b.byte_offset);
                        });
                if (!strict->findings.empty()) return strict_result(invocation,*strict);
            }
			work.specializations += graph.specializations;
			work.instantiated_classes += graph.instantiated_classes;
			work.instantiated_functions += graph.instantiated_functions;
			work.instantiated_variables += graph.instantiated_variables;
			work.constant_evaluations += graph.constant_evaluations;
			work.constant_steps += graph.constant_steps;
			work.constant_call_builds += graph.constant_call_builds;
			work.constant_call_reuses += graph.constant_call_reuses;
			work.constant_interpreter_runs += graph.constant_interpreter_runs;
			work.constant_steps_executed += graph.constant_steps_executed;
			work.constant_steps_reused += graph.constant_steps_reused;
			work.constant_steps_forced += graph.constant_steps_forced;
			work.constant_call_body_requests += graph.constant_call_body_requests;
			work.constant_call_body_executions += graph.constant_call_body_executions;
			work.constant_memo_requests += graph.constant_memo_requests;
			work.constant_memo_hits += graph.constant_memo_hits;
			work.constant_memo_misses += graph.constant_memo_misses;
			work.constant_memo_saturated += graph.constant_memo_saturated;
			telemetry::note_peak(work.constant_call_depth_peak, graph.constant_call_depth_peak);
			work.constant_step_rejections += graph.constant_step_rejections;
			work.constant_depth_rejections += graph.constant_depth_rejections;
			work.constant_call_proof_sites += graph.constant_call_proof_sites;
			work.constant_call_proof_observations += graph.constant_call_proof_observations;
			work.named_jump_requests += graph.named_jump_requests;
			work.named_jump_label_probes += graph.named_jump_label_probes;
			work.named_jump_matches += graph.named_jump_matches;
			work.named_jump_rejections += graph.named_jump_rejections;
			work.deleted_reason_declarations += graph.deleted_reason_declarations;
			work.deleted_reason_uses += graph.deleted_reason_uses;
			work.class_layout_requests += graph.class_layout_requests;
			work.class_layout_hits += graph.class_layout_hits;
			work.class_layout_misses += graph.class_layout_misses;
			work.class_layout_builds += graph.class_layout_builds;
			work.class_layout_dependency_visits += graph.class_layout_dependency_visits;
			work.class_layout_fields += graph.class_layout_fields;
			work.class_layout_bases += graph.class_layout_bases;
			work.layout_work_steps += graph.layout_work_steps;
			work.empty_layout_conflict_checks += graph.empty_layout_conflict_checks;
			work.empty_layout_probes += graph.empty_layout_probes;
			work.virtual_slot_requests += graph.virtual_slot_requests;
			work.virtual_slot_hits += graph.virtual_slot_hits;
			work.virtual_slot_builds += graph.virtual_slot_builds;
			work.named_jump_depth_peak = std::max(work.named_jump_depth_peak,graph.named_jump_depth_peak);
			work.named_jump_cache_hits += graph.named_jump_cache_hits;
			work.named_jump_cache_misses += graph.named_jump_cache_misses;
			work.resolutions += graph.resolutions;
			work.candidates += graph.candidates;
		}
		catch (const sema::SemanticError& e)
		{
            record_native_diagnostic(invocation,"semantic",e.what(),&unit.positions(),e.location());
			std::cerr << "ERROR: " << unit.describe(e.location(), e.what()) << std::endl;
            if(!e.instantiation_context().empty()) {
                if(invocation.diagnostic_result)
                    invocation.diagnostic_result->add("semantic","note",e.instantiation_context(),&unit.positions(),e.location());
                std::cerr << "NOTE: " << unit.describe(e.location(),e.instantiation_context().c_str()) << std::endl;
            }
			return false;
		}
		catch (const lower::LoweringError& e)
		{
            record_native_diagnostic(invocation,"lowering",e.what(),&unit.positions(),e.location());
			std::cerr << "ERROR: " << unit.describe(e.location(), e.what()) << std::endl;
			return false;
		}
		catch (const InternalError& e)
		{
			throw unit.locate(e);
		}
        if(program_unit) {
            if(program_unit->provider) {
                std::vector<uint8_t> image;NativeModuleBmi decoded;
                NativeModuleBmiWork written,read;std::string error;
                if(!encode_native_module_bmi(program_bmi,image,written,error)||
                   !decode_native_module_bmi(image,decoded,read,error)||decoded!=program_bmi||
                   read.records!=written.records||read.bytes!=written.bytes||
                   !group->registry.add(program_unit->module,path,std::move(decoded),read,error)) {
                    std::cerr<<"ERROR: Strict module program typed interface read-back: "<<error<<'\n';return false;
                }
                program_unit->records=read.records;program_unit->bytes=read.bytes;
            }
            if(importer) {
                program_unit->bindings=program_import.semantic.typed_bindings;
                program_unit->calls=program_import.semantic.imported_calls;
                program_unit->reuses=program_import.batch_reuses;
                group->bindings+=program_unit->bindings;group->calls+=program_unit->calls;
                group->reuses+=program_unit->reuses;
                if(program_unit->provider) {
                    group->provider_import_edges+=program_unit->reuses;
                    group->provider_import_calls+=program_unit->calls;
                }
            }
        }
	}
	return true;
}

// -S -emit-lowir: a unit's program as the back end would take it, written
// to `output` (at -O0 each definition as the lowering completes it, as -c
// encodes it).
bool write_unit_lowir(const lowir::Program& program, lowir::DefinitionStream* definitions, const std::string& output)
{
	NativeOutputTransaction transaction(output);
	std::string staged;
	if (transaction.stage_external(staged) &&
		(definitions != nullptr ? lowir::write_program_file(program, *definitions, staged)
							   : lowir::write_program_file(program, staged)) &&
		transaction.commit_external())
		return true;
	std::cerr << "ERROR: cannot write " << output << std::endl;
	return false;
}

bool write_compile_facts(const Invocation& invocation, const lowir::Program& program,
    const std::string& input, cxc::gpu_compile::Device device)
{
    if (invocation.compile_facts_output.empty())
        return true;
    if (!write_dump_file(invocation.compile_facts_output, DumpFileMode::replace,
            [&](cxc::support::DumpOutput& output) {
                return cxc::gpu_compile::emit_native_compile_facts(output,program,device,input);
            }))
    {
        std::cerr << "ERROR: cannot write " << invocation.compile_facts_output << std::endl;
        return false;
    }
    return true;
}

void capture_abi_stats(NativeStrictReport& report,const native::ObjectStats& stats)
{
    report.abi_functions=stats.abi_functions;
    report.abi_calls=stats.abi_calls;
    report.abi_parameter_checks=stats.abi_parameter_checks;
    report.abi_return_checks=stats.abi_return_checks;
    report.abi_register_arguments=stats.abi_register_arguments;
    report.abi_stack_arguments=stats.abi_stack_arguments;
    report.abi_stack_argument_bytes=stats.abi_stack_argument_bytes;
}

native::NativeStrictMachineResult check_empty_strict_machine(
    const native::object::ObjectFile& object, const native::ObjectStats& stats, const lowir::Program& program)
{
    native::NativeStrictMachineResult result;
    if(!empty_strict_program(program) || !stats.retained_machine_ranges.empty() ||
       !stats.pruned_machine_symbols.empty() || stats.select.mir_instructions ||
       object.architecture!=target_model::Architecture::X86_64 || object.assembly_text ||
       !object.assembly_strings.empty() || !object.assembly_fragments.empty() || !object.assembly_symbols.empty() ||
       !object.groups.empty() || object.sections.size()!=1 || object.symbols.size()!=1 ||
       object.sections[0].kind!=native::object::SectionKind::Null || object.sections[0].size ||
       !object.sections[0].bytes.empty() || !object.sections[0].relocations.empty() ||
       object.symbols[0].name || object.symbols[0].value || object.symbols[0].size ||
       object.symbols[0].section || object.strings.empty() || object.strings.front())
        result.unsupported="nonempty low-level state for an empty translation unit";
    return result;
}

// The actual serializer and the existing native ELF reader are independent
// of the object placement records. Compare all loadable sections, contents,
// relocated fields and text symbol identities after the reader's documented
// filtering of debugging/unwind metadata, not a second synthetic encoding.
bool strict_elf_roundtrip(const native::object::ObjectFile& object,
    std::vector<uint8_t>& image, std::string& error,native::object::ObjectFile* observed_decoded=nullptr)
{
    using namespace native::object;
    constexpr uint64_t byte_limit=64u<<20;
    uint64_t bytes=0;
    for(const auto& sec:object.sections) {
        if(sec.bytes.size()>byte_limit-bytes) {error="Native Strict object byte budget exceeded";return false;}
        bytes+=sec.bytes.size();
    }
    encode_elf_object(object,image);
    if(image.empty() || image.size()>byte_limit) {error="Native Strict serialized ELF byte budget exceeded";return false;}
    ObjectFile decoded;
    decoded.path=object.path;
    if(!decode_elf_object(image,decoded,error)) return false;
    if(decoded.architecture!=target_model::Architecture::X86_64) {
        error="serialized object target differs from Native Strict target";return false;
    }
    auto content=[](const ObjectFile& file,const Section& sec) {
        const char* name=file.string(sec.name);
        // This one nonloaded payload must survive exact serialization.
        // The independent record reader still revalidates all actual
        // function/call identities and machine bytes after roundtrip.
        if(sec.kind==SectionKind::Metadata&&
           std::strcmp(name,native::native_runtime_obligation_section)==0)return true;
        return sec.kind!=SectionKind::Null && sec.kind!=SectionKind::Metadata &&
            sec.kind!=SectionKind::MetadataStrings && !sec.elf_note &&
            std::strcmp(name,".eh_frame")!=0 && std::strncmp(name,".gcc_except_table",17)!=0;
    };
    std::vector<uint32_t> mapped(object.sections.size(),UINT32_MAX), reverse(decoded.sections.size(),UINT32_MAX);
    mapped[0]=reverse[0]=0;
    size_t next=1;
    for(uint32_t i=1;i<object.sections.size();++i) {
        const auto& a=object.sections[i];
        if(!content(object,a))continue;
        while(next<decoded.sections.size() && decoded.sections[next].kind==SectionKind::Null)++next;
        if(next==decoded.sections.size()) {error="serialized ELF lost a loadable section";return false;}
        const auto& b=decoded.sections[next];
        if(a.kind!=b.kind || a.size!=b.size || a.align!=b.align || a.bytes!=b.bytes ||
           std::strcmp(object.string(a.name),decoded.string(b.name)) ||
           a.relocations.size()!=b.relocations.size() || a.merge_size!=b.merge_size || a.merge_strings!=b.merge_strings) {
            error="serialized ELF section contents or layout disagree with placed object";return false;
        }
        mapped[i]=static_cast<uint32_t>(next);reverse[next]=i;++next;
    }
    while(next<decoded.sections.size() && decoded.sections[next].kind==SectionKind::Null)++next;
    if(next!=decoded.sections.size()) {error="serialized ELF introduced an unexpected loadable section";return false;}
    auto normalized_section=[&](uint32_t sec,bool from_reader) {
        if(sec==kAbsoluteSection || sec==kCommonSection || sec==kUndefinedSection)return sec;
        if(from_reader) return sec<reverse.size()?reverse[sec]:UINT32_MAX;
        return sec<mapped.size() && mapped[sec]!=UINT32_MAX ? sec:UINT32_MAX;
    };
    using SymbolKey=std::tuple<std::string,uint32_t,uint64_t,uint64_t,Binding,SymbolType,Visibility>;
    auto key=[&](const ObjectFile& file,const Symbol& s,bool reader) {
        return SymbolKey{file.string(s.name),normalized_section(s.section,reader),s.value,s.size,s.binding,s.type,s.visibility};
    };
    for(uint32_t i=1;i<object.sections.size();++i) {
        if(mapped[i]==UINT32_MAX)continue;
        const auto& a=object.sections[i]; const auto& b=decoded.sections[mapped[i]];
        for(size_t j=0;j<a.relocations.size();++j) {
            const auto& x=a.relocations[j]; const auto& y=b.relocations[j];
            if(x.offset!=y.offset || x.type!=y.type || x.addend!=y.addend ||
                x.symbol>=object.symbols.size() || y.symbol>=decoded.symbols.size() ||
                key(object,object.symbols[x.symbol],false)!=key(decoded,decoded.symbols[y.symbol],true) ||
                normalized_section(object.symbols[x.symbol].section,false)==UINT32_MAX) {
                error="serialized ELF relocation disagrees with placed object";return false;
            }
        }
    }
    std::vector<SymbolKey> source,actual;
    for(const auto& s:object.symbols)
        if(s.section<object.sections.size() && object.sections[s.section].kind==SectionKind::Text)
            source.push_back(key(object,s,false));
    for(const auto& s:decoded.symbols)
        if(s.section<decoded.sections.size() && decoded.sections[s.section].kind==SectionKind::Text)
            actual.push_back(key(decoded,s,true));
    std::sort(source.begin(),source.end());std::sort(actual.begin(),actual.end());
    if(source!=actual) {error="serialized ELF text symbols disagree with placed object";return false;}
    // The diagnostic provider route may inspect the same successful reader
    // result; all existing callers and checks remain unchanged.
    if(observed_decoded)*observed_decoded=std::move(decoded);
    return true;
}

// One verifier for genuine placed ObjectFile and actual serializer bytes,
// regardless of whether the caller can publish them.
cxc::gpu_compile::NativeProgramPhysicalAbiObservation evaluate_native_program_physical_scope(
    const lowir::Program& program,const native::object::ObjectFile& object,
    const native::ObjectStats& stats,std::vector<uint8_t>* program_elf_image,bool ordinary_delivery,
    NativeProgramPhysicalScopeIdentity* origin=nullptr) {
    cxc::gpu_compile::NativeProgramPhysicalAbiObservation physical;
    if(stats.selected_caller_abi.observed()) {
        // Existing independent physical verifier on actual placed ranges.
        bool identity=stats.pruned_machine_symbols.empty();
        uint64_t actual_bytes=0;
        for(const auto& range:stats.retained_machine_ranges) {
            if(range.lowir_symbol>=program.symbols.size()||range.object_symbol>=object.symbols.size()) {
                identity=false;break;
            }
            const auto& sym=program.symbols[range.lowir_symbol];
            const auto name=sym.metadata.object?sym.metadata.object:sym.name;
            if(!name||name>=program.names.size()||object.symbols[range.object_symbol].name>=object.strings.size()||
               std::strcmp(program.spelling(name),object.symbol_name(range.object_symbol))) {
                identity=false;break;
            }
            actual_bytes+=range.size;
        }
        if(!identity)physical.error="actual physical Program symbol identity";
        else {
            const auto generic=native::ValidateNativeStrictMachine(object,stats.retained_machine_ranges);
            if(!generic.supported())physical.error="generic machine observation: "+generic.unsupported;
            else if(generic.functions!=5||generic.code_bytes!=actual_bytes)
                physical.error="generic physical range coverage differs";
            else physical=native::observe_native_program_caller_machine(object,stats.retained_machine_ranges,
                stats.program_caller_abi,stats.selected_caller_abi);
            physical.generic_functions=generic.functions;physical.generic_instructions=generic.instructions;
            physical.generic_bytes=generic.code_bytes;physical.generic_branches=generic.branch_checks;
            physical.generic_relocations=generic.relocation_checks;
        }
    }
    const auto& layout=stats.program_caller_abi.layout;
    auto& elf=physical.layout_elf;
    if(!layout.observed())elf.error=layout.error;
    else if(!physical.provider_machine.observed())elf.error="layout-provider-machine-prerequisite";
    else if(!program_elf_image||layout.symbol>=program.symbols.size())elf.error="layout-actual-image-identity";
    else {
        const auto& sym=program.symbols[layout.symbol];
        const auto name=sym.metadata.object?sym.metadata.object:sym.name;
        if(!name||name>=program.names.size()||sym.kind!=lowir::SymbolKind::GlobalDefinition||
            sym.metadata.linkage!=ir_model::LLM_C||sym.metadata.binding!=ir_model::SBM_STRONG||
            sym.metadata.storage!=ir_model::GSM_READONLY)elf.error="layout-actual-program-symbol";
        else {
            const native::NativeExpectedProviderLayoutIdentity id{layout.symbol,program.spelling(name),
                uint8_t(sym.metadata.visibility),layout.values};
            const auto placed=native::observe_native_program_layout_placed(object,stats.retained_machine_ranges,
                stats.program_caller_abi,physical,id,stats.program_layout_object_symbol);
            if(!placed.observed())elf.error=placed.unsupported;
            else {
                elf.placed_object_symbol=placed.object_symbol;elf.placed_items=placed.items;
                elf.placed_bytes=placed.bytes;elf.placed_alignment=placed.alignment;elf.group_checks=1;
                std::vector<uint8_t> image;std::string error;native::object::ObjectFile decoded;
                if(!strict_elf_roundtrip(object,image,error,&decoded))elf.error="layout-elf-roundtrip: "+error;
                else {
                    elf=native::observe_native_program_layout_decoded(object,decoded,stats.retained_machine_ranges,
                        id,placed,image.size());
                    if(elf.observed()) {
                        // Retain the very same verified bytes. Only the ordinary
                        // route supplies its existing atomic writer transaction.
                        *program_elf_image=std::move(image);elf.exact_image_retained=true;
                        elf.image_reused=ordinary_delivery;
                        if(origin)*origin={&program,&object,program_elf_image,program_elf_image->data(),program_elf_image->size()};
                    }
                }
            }
        }
    }
    physical.entry_abi=native::reconcile_native_program_entry_abi(stats.program_caller_abi,
        stats.selected_caller_abi,physical,stats.retained_machine_ranges,stats.program_entry_abi);
    physical.target_abi=native::observe_native_program_target_abi(program,object,stats.retained_machine_ranges,
        stats.program_caller_abi,stats.selected_caller_abi,physical);
    return physical;
}

// With `lowir_output`, -S -emit-lowir: the program is written there as text
// instead of compiled. A source LTO group shares the program and the lowering.
bool compile_native_sources(SourceInputs sources, const Invocation& invocation, native::EhModel eh_model,
	native::object::ObjectFile& object, const std::string* lowir_output = nullptr,
    std::vector<uint8_t>* strict_elf = nullptr,const std::string* program_facts_stage=nullptr,
    std::vector<uint8_t>* program_elf_image=nullptr,NativeProgramGroupedOwnership* grouped_ownership=nullptr)
{
	const cxc::support::PhaseMark start = cxc::support::phase_now();
	lowir::Program program;
	lower::ProgramLowering lowering(program);
	native::ObjectStats stats;
	stats.clocks = invocation.stats;
	stats.census = invocation.function_census;
    const bool proof_audit=invocation.native_strict||invocation.provisional_runtime;
    stats.strict_machine = proof_audit;
	const bool arm = target_model::is_aarch64(invocation.target);
	const PreprocessorOptions& options = source_group_preprocessor(sources, invocation);
	std::unique_ptr<native::ObjectBuilder> builder;
	if (!arm)
	{
		native::X86CodeOptions code = invocation.x86_code;
		if (invocation.c_preprocessor && invocation.target == native::Target::Linux)
			code.unwind_tables = native_unwind_tables(invocation, options);
		builder.reset(new native::ObjectBuilder(program, stats, eh_model, invocation.optimizer.level,
			invocation.position_independent, invocation.target, invocation.red_zone, invocation.function_sections,
			code, options.source_lex.compile_device));
	}
	// At -O0 each definition is encoded (or written) as the lowering
	// completes it; an optimizing level keeps the program until the
	// optimizer has run.
	lowir::DefinitionStream definitions;
	const bool streaming = !proof_audit && (!invocation.typed_facts_result || invocation.impact_only) &&
		invocation.compile_facts_output.empty() && invocation.program_facts_output.empty() &&
		invocation.optimizer.level == 0 && (!arm || lowir_output != nullptr);
	lowir::DefinitionSink* sink =
		lowir_output != nullptr ? static_cast<lowir::DefinitionSink*>(&definitions) : builder.get();
	NativeLoweredImpact lower_observer(sink);
	if (streaming)
		lowering.set_definition_stream(invocation.impact_only ? &lower_observer : sink);
	lowering.set_object_mode(true);
	lowering.set_c_constant_demand(!invocation.debug_info);
	lowering.set_debug_locations(proof_audit || invocation.debug_info || !invocation.compile_facts_output.empty() || !invocation.program_facts_output.empty());
	lowering.set_debug_types(invocation.debug_types);
	lowering.set_host_objects(eh_model == native::EhModel::Host);
	lowering.set_macho_objects(target_model::is_darwin(invocation.target));
	lowering.set_optimizing(true);
	lowering.set_strict_aliasing(invocation.strict_aliasing);
	lowering.set_symbol_visibility(invocation.visibility, invocation.visibility_inlines_hidden);
	lowering.set_popcnt(options.popcnt);
	if (invocation.whole_source_lto)
		lowering.merge_inline_variables();
	double front_ms = 0;
	UnitWork work;
	const Input* input = sources.begin;
    NativeStrictReport strict;
    strict.provisional_runtime=invocation.provisional_runtime;
    GroupedExpectedSourceCollection expected_collection;
    expected_collection.candidate_eligible=proof_audit&&invocation.native_strict&&invocation.strict_program&&
        invocation.ownership&&!invocation.module_program&&!invocation.provisional_runtime&&
        invocation.exceptions==SourceExceptions::Disabled&&!options.modes.exceptions&&
        sources.end-sources.begin==2&&eh_model==native::EhModel::Course&&
        invocation.target==native::Target::Linux&&!arm&&!streaming&&invocation.optimizer.level==0&&
        options.language==SourceLanguage::Cxx&&options.cxx_freestanding&&
        options.source_lex.compile_device==cxc::gpu_compile::Device::cpu&&
        invocation.c_environment==CEnvironment::Freestanding&&
        !invocation.native_sdk.root.empty()&&invocation.native_sdk.freestanding_headers_selected&&
        !lowir_output&&!program_facts_stage&&!invocation.syntax_only&&!invocation.x86_code.assembly_text;
    const auto capture_expected_collection=[&]() {
        strict.grouped_expected_diagnostic_collection_provider_pending=expected_collection.provider_pending;
        strict.grouped_expected_diagnostic_collection_caller_attempted=expected_collection.caller_attempted;
        strict.grouped_expected_diagnostic_collection_caller_source_checked=expected_collection.caller_source_checked;
        strict.grouped_expected_diagnostic_collection_lowered_units=expected_collection.lowered_units;
        if(expected_collection.candidate_attempted&&expected_collection.caller_attempted&&!expected_collection.caller_source_checked)
            expected_collection.candidate_failure="candidate-caller-source-incomplete";
        strict.grouped_expected_candidate_attempted=expected_collection.candidate_attempted;
        strict.grouped_expected_candidate_provider_captured=expected_collection.captures[0].observed();
        strict.grouped_expected_candidate_caller_captured=expected_collection.captures[1].observed();
        strict.grouped_expected_candidate_failure=expected_collection.candidate_failure?expected_collection.candidate_failure:"";
        strict.grouped_expected_candidate_provider_definitions=expected_collection.captures[0].observed()?expected_collection.captures[0].definitions:0;
        strict.grouped_expected_candidate_caller_definitions=expected_collection.captures[1].observed()?expected_collection.captures[1].definitions:0;
    };
    const auto finish_expected_collection=[&]() {
        capture_expected_collection();
        if(expected_collection.candidate_attempted) {
            const auto* message=expected_collection.candidate_failure?expected_collection.candidate_failure:
                "grouped expected local Program preopt observed; machine, ELF, ABI and final admission remain unsupported";
            strict.findings.push_back({"CXN0001",message,input->name,0,0,true});
        }
        if(strict.grouped_expected_candidate_machine_attempted) {
            const auto message=strict.grouped_expected_candidate_machine_completed?
                std::string("grouped expected private machine selection completed; physical ELF, ABI and final admission remain unsupported"):
                "grouped expected private Strict backend refusal: "+strict.grouped_expected_candidate_machine_failure;
            strict.findings.push_back({"CXN0001",message,input->name,0,0,true});
        }
        if(strict.grouped_expected_candidate_physical_attempted) {
            const auto message=strict.grouped_expected_candidate_physical_observed?
                std::string("grouped expected private exact physical image observed; final admission remains unsupported"):
                "grouped expected private physical refusal: "+strict.grouped_expected_candidate_physical_failure;
            strict.findings.push_back({"CXN0001",message,input->name,0,0,true});
        }
        if(!expected_collection.caller_source_checked)
            strict.findings.push_back({"CXN0001","grouped expected caller source collection incomplete",input->name,0,0,true});
        // Still a rejected source-only transaction, not verified lowering.
        (void)strict_result(invocation,strict);
        return false;
    };
	try
	{
		auto unit_start = start;
        std::vector<std::string> strict_dependencies;
        StrictObjectRegions strict_objects;
        StrictPairs strict_pairs;
        native::NativeStrictParserAbi parser_abi;
        native::NativeStrictParserForward parser_forward;
        StrictMutableRegions mutable_regions;StrictIntegerFunctions integer_functions;
        cxc::gpu_compile::NativeProgramSites group_sites;
        std::optional<ExpectedProviderSelectionProbe> selection_probe;
		for (const Input* source = sources.begin; source != sources.end; ++source)
		{
			input = source;
            cxc::gpu_compile::NativeProgramUnitSites* group_unit=nullptr;
            if(!invocation.program_facts_output.empty()||expected_collection.candidate_eligible) {
                const auto index=static_cast<size_t>(source-sources.begin);
                if(index>=group_sites.size())return false;
                group_unit=&group_sites[index];group_unit->source=source->name;
            }
            GroupedExpectedSourceCollection* collect_expected=nullptr;
            if(proof_audit&&invocation.strict_program&&sources.end-sources.begin==2&&
               !lowir_output&&!program_facts_stage&&!invocation.x86_code.assembly_text&&
               (source==sources.begin||expected_collection.provider_pending)) {
                collect_expected=&expected_collection;
                if(source!=sources.begin)expected_collection.caller_attempted=true;
            }
            const bool lowered=lower_source(*input, invocation, lowering, work, front_ms, unit_start, proof_audit ? &strict : nullptr,
                proof_audit ? &strict_dependencies : nullptr, proof_audit ? &strict_objects : nullptr,
                proof_audit ? &mutable_regions : nullptr,proof_audit ? &integer_functions : nullptr,group_unit,
                proof_audit&&sources.end-sources.begin==1&&!lowir_output&&
                !program_facts_stage&&!invocation.x86_code.assembly_text?&selection_probe:nullptr,collect_expected,
                proof_audit?&strict_pairs:nullptr);
            if(!lowered) {
                if(expected_collection.provider_pending) {
                    if(source==sources.begin&&!expected_collection.caller_attempted) {
                        if(expected_collection.candidate_attempted&&!expected_collection.captures[0].observed())
                            return finish_expected_collection();
                        unit_start=cxc::support::phase_now();
                        continue;
                    }
                    if(expected_collection.candidate_attempted&&expected_collection.captures[0].observed()&&
                       expected_collection.captures[1].observed()&&expected_collection.lowered_units==2) {
                        // Both semantic arenas have now been destroyed.
                        lowering.finish();
                        const auto bridge=cxc::gpu_compile::join_native_program_source_bridge(program,group_sites,
                            expected_collection.captures[0],expected_collection.captures[1]);
                        strict.grouped_expected_candidate_bridge_observed=bridge.observed();
                        expected_collection.candidate_failure=bridge.error;
                        if(bridge.observed()) {
                            for(const auto& owner:bridge.owners)if(owner.slot!=lowir::kNoId)++strict.grouped_expected_candidate_owners;
                            for(const auto& read:bridge.reads)if(read.field.instruction!=lowir::kNoId)++strict.grouped_expected_candidate_reads;
                            lowir::Diagnostic invalid;
                            if(!lowir::validate_constructed_program(program,invalid)) {
                                strict.findings.push_back({"CXN0001","invalid grouped candidate LowIR: "+lowir::describe(program,invalid),input->name,0,0,true});
                                expected_collection.candidate_failure="candidate-invalid-lowir";
                            }else {
                                const auto facts=cxc::gpu_compile::analyze_lowir_facts(program,options.source_lex.compile_device);
                                cxc::gpu_compile::NativeProgramCallerAbiSeal seal;
                                if(cxc::gpu_compile::evaluate_native_program_preopt_scope(program,facts,group_sites,seal)) {
                                    expected_collection.candidate_failure=cxc::gpu_compile::native_program_source_bridge_preopt(program,bridge,seal);
                                    strict.grouped_expected_candidate_preopt_observed=expected_collection.candidate_failure==nullptr;
                                    strict.grouped_expected_candidate_calls=seal.count;
                                    if(strict.grouped_expected_candidate_preopt_observed&&builder&&stats.strict_machine&&
                                       invocation.optimizer.level==0&&!streaming&&eh_model==native::EhModel::Course) {
                                        // O0 optimize_unit is an actual no-op. Bind the
                                        // exact same-live source and selected preopt seal.
                                        optimize_unit(program,invocation,eh_model,options.language);
                                        stats.program_caller_abi=seal;
                                        const auto gate=native::NativeProgramCandidateMachineGate::bind(program,bridge,
                                            stats.program_caller_abi,invocation.target,options.source_lex.compile_device,
                                            eh_model,invocation.optimizer.level,stats.strict_machine,
                                            invocation.exceptions==SourceExceptions::Disabled&&!options.modes.exceptions,
                                            streaming,invocation.x86_code.assembly_text);
                                        if(!gate.observed()) {
                                            strict.grouped_expected_candidate_machine_failure=gate.error();
                                            strict.findings.push_back({"CXN0001",std::string("grouped expected private machine gate refusal: ")+gate.error(),input->name,0,0,true});
                                            return finish_expected_collection();
                                        }
                                        const auto final_input=NativeProgramGroupedFinalInput::bind(program,expected_collection.captures,
                                            bridge,gate,stats.program_caller_abi,expected_collection.pending,
                                            strict.findings.size(),unsigned(options.cxx_edition));
                                        if(!final_input.observed()) {
                                            strict.findings.push_back({"CXN0001",std::string("grouped expected final prebind refusal: ")+final_input.error(),input->name,0,0,true});
                                            return finish_expected_collection();
                                        }
                                        stats.candidate_machine=&gate;
                                        for(unsigned i=0;i<bridge.providers.size();++i)
                                            stats.expected_provider_abi[i].function=bridge.providers[i];
                                        strict.grouped_expected_candidate_machine_attempted=true;
                                        native::object::ObjectFile staged;
                                        staged.path=input->name;staged.assembly_text=false;
                                        try {
                                            builder->finish(staged);
                                            strict.grouped_expected_candidate_machine_completed=true;
                                            strict.grouped_expected_candidate_machine_failure.clear();
                                        }catch(const native::BackendError& e) {
                                            strict.grouped_expected_candidate_machine_failure=e.what();
                                        }
                                        strict.grouped_expected_candidate_machine_abi_functions=stats.abi_functions;
                                        strict.grouped_expected_candidate_machine_abi_calls=stats.abi_calls;
                                        strict.grouped_expected_candidate_machine_abi_parameters=stats.abi_parameter_checks;
                                        strict.grouped_expected_candidate_machine_abi_returns=stats.abi_return_checks;
                                        strict.grouped_expected_candidate_machine_register_arguments=stats.abi_register_arguments;
                                        strict.grouped_expected_candidate_machine_stack_arguments=stats.abi_stack_arguments;
                                        strict.grouped_expected_candidate_machine_stack_argument_bytes=stats.abi_stack_argument_bytes;
                                        strict.grouped_expected_candidate_machine_provider_own_entries=stats.expected_provider_abi_entries;
                                        strict.grouped_expected_candidate_machine_mir_instructions=stats.select.mir_instructions;
                                        strict.grouped_expected_candidate_machine_retained=stats.retained_machine_ranges.size();
                                        strict.grouped_expected_candidate_machine_pruned=stats.pruned_machine_symbols.size();
                                        stats.candidate_machine=nullptr;
                                        if(strict.grouped_expected_candidate_machine_completed) {
                                            strict.grouped_expected_candidate_physical_attempted=true;
                                            std::vector<uint8_t> retained;
                                            NativeProgramPhysicalScopeIdentity origin{};
                                            const auto physical=evaluate_native_program_physical_scope(program,staged,stats,&retained,false,&origin);
                                            strict.grouped_expected_candidate_physical_exact_image_retained=physical.layout_elf.exact_image_retained;
                                            auto& failure=strict.grouped_expected_candidate_physical_failure;
                                            if(!physical.observed())failure=physical.error;
                                            else if(!physical.control.observed())failure=physical.control.error;
                                            else if(!physical.provider_machine.observed())failure=physical.provider_machine.error;
                                            else if(!physical.layout_elf.observed())failure=physical.layout_elf.error;
                                            else if(!physical.entry_abi.observed())failure=physical.entry_abi.error;
                                            else if(!physical.target_abi.observed())failure=physical.target_abi.error;
                                            else if(!physical.layout_elf.exact_image_retained||physical.layout_elf.image_reused||
                                                retained.empty()||retained.size()!=physical.layout_elf.elf_bytes||
                                                stats.abi_functions!=stats.retained_machine_ranges.size()||!stats.pruned_machine_symbols.empty())
                                                failure="candidate retained image or machine coverage";
                                            else failure.clear();
                                            strict.grouped_expected_candidate_physical_observed=failure.empty();
                                            strict.grouped_expected_candidate_physical_generic_functions=physical.generic_functions;
                                            strict.grouped_expected_candidate_physical_generic_instructions=physical.generic_instructions;
                                            strict.grouped_expected_candidate_physical_generic_bytes=physical.generic_bytes;
                                            strict.grouped_expected_candidate_physical_control_hypotheses=physical.control.hypotheses;
                                            strict.grouped_expected_candidate_physical_provider_functions=physical.provider_machine.functions;
                                            strict.grouped_expected_candidate_physical_provider_echoes=physical.provider_machine.echoes;
                                            strict.grouped_expected_candidate_physical_placed_items=physical.layout_elf.placed_items;
                                            strict.grouped_expected_candidate_physical_decoded_items=physical.layout_elf.decoded_items;
                                            strict.grouped_expected_candidate_physical_elf_bytes=physical.layout_elf.elf_bytes;
                                            strict.grouped_expected_candidate_physical_entry_definitions=physical.entry_abi.definitions;
                                            strict.grouped_expected_candidate_physical_target_definitions=physical.target_abi.definitions;
                                            strict.grouped_expected_candidate_physical_target_calls=physical.target_abi.calls;
                                            if(strict.grouped_expected_candidate_physical_observed) {
                                                const auto ownership=NativeProgramGroupedOwnership::seal(final_input,program,staged,stats,physical,origin,retained);
                                                if(!ownership.observed()||!grouped_ownership||!strict_elf||strict.findings.size()!=7) {
                                                    strict.findings.push_back({"CXN0001",
                                                        std::string("grouped expected final scoped refusal: ")+
                                                        (ownership.observed()?"missing final transaction or exact pending rows":ownership.error()),input->name,0,0,true});
                                                }else {
                                                    // Prebind and seal prove only the exact typed
                                                    // 4+3 source pending row intervals. Preserve their
                                                    // actual diagnostic material as discharged, not errors.
                                                    capture_expected_collection();
                                                    for(auto& row:strict.findings)strict.grouped_expected_discharged.push_back(std::move(row));
                                                    strict.findings.erase(strict.findings.begin(),strict.findings.begin()+7);
                                                    strict.grouped_expected_ownership=ownership;
                                                    strict.object_bytes=ownership.bytes();
                                                    strict.validated_lowir=true;strict.validated_machine=true;
                                                    strict.validated_object=true;strict.validated_abi=true;
                                                    if(!strict_result(invocation,strict))return false;
                                                    *grouped_ownership=ownership;
                                                    *strict_elf=std::move(retained);
                                                    return true;
                                                }
                                            }
                                            // Any incomplete candidate remains local and refused.
                                        }
                                        // staged is discarded regardless of actual result.
                                    }
                                }else expected_collection.candidate_failure="candidate-preopt-evaluation-unavailable";
                            }
                        }
                    }
                    return finish_expected_collection();
                }
                return false;
            }
            if(collect_expected)++expected_collection.lowered_units;
            if(expected_collection.provider_pending)return finish_expected_collection();
			if (source + 1 != sources.end)
				unit_start = cxc::support::phase_now();
		}
        if (invocation.syntax_only && invocation.compile_facts_output.empty() && !proof_audit)
            return true;
        if(invocation.recheck&&invocation.recheck->proof.reused) {
            object=std::move(invocation.recheck->object);
            return true;
        }
        lowering.finish();
        if(selection_probe) {
            // No object transaction, serialization or normal acceptance is
            // reachable. Keep the actual backend strict ABI checker enabled.
            const auto fail=[&](const std::string& why) {
                strict.findings.push_back({"CXN0001",why,input->name,0,0,true});
                strict.findings.push_back({"CXN0001","expected provider physical machine/ELF/ABI and return lifetime/runtime proof remain unsupported",input->name,0,0,true});
                (void)strict_result(invocation,strict);
                return false;
            };
            ++strict.expected_provider_selection_sealed;
            if(!proof_audit||!invocation.native_strict||invocation.provisional_runtime||
               !stats.strict_machine||!builder||streaming||arm||eh_model!=native::EhModel::Course||
               invocation.optimizer.level!=0||sources.end-sources.begin!=1||lowir_output||
               program_facts_stage||invocation.x86_code.assembly_text||
               !strict.expected_provider_preopt_pending||strict.expected_source_pending!=3||
               !strict.findings.empty())
                return fail("expected provider diagnostic selection route differs");
            const auto& witness=*selection_probe;
            // Same real O0 optimizer entry, followed by the independently
            // checked finalized numeric data and return bodies.
            optimize_unit(program,invocation,eh_model,options.language);
            const auto data=cxc::gpu_compile::observe_strict_expected_provider_data(program,witness.layout,witness.values);
            const auto returns=cxc::gpu_compile::observe_strict_expected_provider_returns(program,witness.identities,witness.sites);
            unsigned definitions=0;
            for(const auto& sym:program.symbols)definitions+=sym.kind==lowir::SymbolKind::FunctionDefinition;
            if(!data.observed()||!returns.observed()||definitions!=returns.functions)
                return fail("expected provider finalized numeric witness differs");
            lowir::Diagnostic invalid;
            if(!lowir::validate_constructed_program(program,invalid))
                return fail("invalid LowIR before machine selection: "+lowir::describe(program,invalid));
            ++strict.expected_provider_selection_structural;
            const auto lifetime=cxc::gpu_compile::observe_strict_expected_provider_lifetime(program,witness.identities,witness.sites);
            if(!lifetime.observed())
                return fail("expected provider diagnostic local lifetime refusal: "+std::string(lifetime.error));
            strict.expected_provider_lifetime_closures=lifetime.closures;
            strict.expected_provider_lifetime_destructors=lifetime.destructors;
            strict.expected_provider_lifetime_returns=lifetime.returns;
            strict.expected_provider_lifetime_regions=lifetime.regions;
            strict.expected_provider_lifetime_materialized=lifetime.materialized;
            strict.expected_provider_lifetime_cleanup_entries=lifetime.cleanup_entries;
            // Exactly the three source-backed numeric own definitions.
            // This local stats instance is not an ordinary or final Strict
            // ABI grant, and no call contract is created.
            for(unsigned i=0;i<witness.identities.size();++i)
                stats.expected_provider_abi[i].function=witness.identities[i].symbol;
            ++strict.expected_provider_selection_attempts;
            const auto observe=[&] {
                strict.expected_provider_selection_own_abi_entries=stats.expected_provider_abi_entries;
                capture_abi_stats(strict,stats);
                strict.expected_provider_selection_mir_instructions=stats.select.mir_instructions;
                strict.expected_provider_selection_retained=stats.retained_machine_ranges.size();
                strict.expected_provider_selection_pruned=stats.pruned_machine_symbols.size();
            };
            native::object::ObjectFile staged;
            try {
                staged.path=input->name;
                staged.assembly_text=false;
                builder->finish(staged);
                ++strict.expected_provider_selection_completed;
                observe();
            } catch(const native::BackendError& e) {
                ++strict.expected_provider_selection_refused;
                observe();
                return fail("expected provider diagnostic backend refusal: "+std::string(e.what()));
            }
            if(strict.expected_provider_selection_own_abi_entries!=returns.functions||
               strict.abi_functions!=returns.functions||strict.abi_calls||
               strict.expected_provider_selection_retained!=returns.functions||
               strict.expected_provider_selection_pruned)
                return fail("expected provider diagnostic own ABI/selection coverage differs");
            // Independent generic decoder still covers the whole real local
            // object. This observation never sets validatedMachine.
            const auto generic=native::ValidateNativeStrictMachine(staged,stats.retained_machine_ranges);
            strict.expected_provider_generic_machine_functions=generic.functions;
            strict.expected_provider_generic_machine_instructions=generic.instructions;
            strict.expected_provider_generic_machine_bytes=generic.code_bytes;
            strict.expected_provider_generic_machine_branches=generic.branch_checks;
            strict.expected_provider_generic_machine_relocations=generic.relocation_checks;
            strict.expected_provider_generic_machine_sections=generic.section_checks;
            strict.expected_provider_generic_machine_symbols=generic.symbol_checks;
            if(!generic.supported())
                return fail("expected provider diagnostic generic machine refusal: "+generic.unsupported);
            std::array<native::NativeExpectedProviderMachineIdentity,3> exact{};
            for(unsigned i=0;i<exact.size();++i) {
                const auto& id=witness.identities[i];
                exact[i]={id.symbol,id.error,id.enum_bits};
            }
            // Check actual LowIR-to-object identity rather than treating
            // a spelling as enrollment. Both names are already bound.
            for(const auto& range:stats.retained_machine_ranges) {
                if(range.lowir_symbol>=program.symbols.size()||range.object_symbol>=staged.symbols.size())
                    return fail("expected provider diagnostic physical symbol bounds");
                const auto& sym=program.symbols[range.lowir_symbol];
                const auto name=sym.metadata.object?sym.metadata.object:sym.name;
                if(!name||name>=program.names.size()||
                   staged.symbols[range.object_symbol].name>=staged.strings.size()||
                   std::strcmp(program.spelling(name),staged.symbol_name(range.object_symbol)))
                    return fail("expected provider diagnostic physical symbol identity differs");
            }
            const auto physical=native::observe_expected_provider_machine(staged,stats.retained_machine_ranges,exact);
            if(!physical.observed())
                return fail("expected provider diagnostic independent machine refusal: "+std::string(physical.unsupported));
            if(physical.functions!=generic.functions||physical.instructions!=generic.instructions||
               physical.bytes!=generic.code_bytes||generic.branch_checks)
                return fail("expected provider diagnostic generic and exact machine coverage differs");
            strict.expected_provider_exact_machine_functions=physical.functions;
            strict.expected_provider_exact_machine_instructions=physical.instructions;
            strict.expected_provider_exact_machine_bytes=physical.bytes;
            strict.expected_provider_exact_machine_stores=physical.stores;
            strict.expected_provider_exact_machine_returns=physical.returns;
            // One actual bound numeric layout identity from the same
            // finalized Program. No name-based source enrollment.
            if(witness.layout>=program.symbols.size())
                return fail("expected provider diagnostic layout symbol bounds");
            const auto& layout=program.symbols[witness.layout];
            const auto name=layout.metadata.object?layout.metadata.object:layout.name;
            if(!name||name>=program.names.size()||layout.kind!=lowir::SymbolKind::GlobalDefinition||
               layout.metadata.linkage!=ir_model::LLM_C||layout.metadata.binding!=ir_model::SBM_STRONG||
               layout.metadata.storage!=ir_model::GSM_READONLY)
                return fail("expected provider diagnostic layout symbol identity differs");
            const native::NativeExpectedProviderLayoutIdentity layout_identity{
                witness.layout,program.spelling(name),uint8_t(layout.metadata.visibility),witness.values};
            const auto placed=native::observe_expected_provider_layout(staged,layout_identity);
            if(!placed.observed())
                return fail("expected provider diagnostic placed layout refusal: "+std::string(placed.unsupported));
            ++strict.expected_provider_placed_layout_objects;
            strict.expected_provider_placed_layout_items=placed.items;
            strict.expected_provider_placed_layout_bytes=placed.bytes;
            strict.expected_provider_placed_layout_alignment=placed.alignment;
            // Real serializer and existing reader checks, in-memory only.
            // The decoded data symbol needs its own exact proof (the
            // generic roundtrip independently compares text symbols).
            std::vector<uint8_t> image;
            std::string elf_error;
            native::object::ObjectFile decoded;
            if(!strict_elf_roundtrip(staged,image,elf_error,&decoded))
                return fail("expected provider diagnostic ELF refusal: "+elf_error);
            ++strict.expected_provider_diagnostic_elf_roundtrips;
            strict.expected_provider_diagnostic_elf_bytes=image.size();
            const auto reread=native::observe_expected_provider_layout(decoded,layout_identity);
            if(!reread.observed())
                return fail("expected provider diagnostic decoded layout refusal: "+std::string(reread.unsupported));
            if(placed.items!=reread.items||placed.bytes!=reread.bytes||placed.alignment!=reread.alignment)
                return fail("expected provider diagnostic placed and decoded layout coverage differs");
            ++strict.expected_provider_decoded_layout_objects;
            strict.expected_provider_decoded_layout_items=reread.items;
            strict.expected_provider_decoded_layout_bytes=reread.bytes;
            strict.expected_provider_decoded_layout_alignment=reread.alignment;
            return fail("expected provider diagnostic local lifetime and physical observations; no final proof");
        }
        if (invocation.typed_facts_result) {
            if (invocation.impact_only)
                lower_observer.finish(program,streaming,invocation.typed_facts_result->semantic_json);
            else invocation.typed_facts_result->observe_lowering(program);
        }
        if(invocation.module_import_result) {
            auto& plan=*invocation.module_import_result;
            std::unordered_map<std::string,const NativeModuleBmiRecord*> records;
            std::unordered_set<std::string> selected(plan.semantic.imported_symbols.begin(),plan.semantic.imported_symbols.end());
            for(const auto& spec:plan.specs)records.emplace(spec.record->symbol,spec.record);
            auto scalar=[](uint8_t tag) {
                const lowir::TypeKind kinds[]={lowir::TypeKind::Void,lowir::TypeKind::I32,lowir::TypeKind::U32,lowir::TypeKind::U8};
                return lowir::Type::scalar(kinds[tag]);
            };
            const auto fail=[&](){
                std::cerr<<"ERROR: native module import actual LowIR declaration disagrees with typed C ABI signature\n";
                return false;
            };
            std::unordered_set<std::string> lowered;
            for(const auto& sym:program.symbols) {
                const auto name_id=sym.metadata.object?sym.metadata.object:sym.name;
                if(name_id>=program.names.size())continue;
                std::string name=program.spelling(name_id);
                const auto it=records.find(name);
                if(it==records.end())continue;
                if(!selected.count(name)||sym.kind!=lowir::SymbolKind::FunctionDeclaration||
                   sym.metadata.linkage!=ir_model::LLM_C||sym.metadata.binding==ir_model::SBM_INTERNAL||
                   sym.metadata.binding==ir_model::SBM_WEAK||sym.detail>=program.functions.size()||
                   program.functions[sym.detail].body||!lowered.insert(name).second)
                    return fail();
                const auto& fn=program.functions[sym.detail];
                if(fn.signature>=program.signatures.size())return fail();
                const auto& sig=program.signatures[fn.signature];
                const auto& record=*it->second;
                if(sig.result!=scalar(record.result)||sig.parameter_count!=record.parameters.size()||
                   sig.boundary.arity!=ir_model::CAM_FIXED||sig.boundary.result_classes)return fail();
                const auto* params=program.parameters_of(sig);
                for(uint32_t i=0;i<sig.parameter_count;++i)
                    if(params[i].type!=scalar(record.parameters[i])||params[i].pass!=ir_model::PPM_DIRECT||
                       params[i].classes||params[i].object_bytes)return fail();
                plan.lowered_symbols.push_back(std::move(name));
            }
        }
        std::unordered_set<uint32_t> checked_symbols, expected_machine_symbols,checked_division_symbols;
        std::unique_ptr<NativeOutputTransaction> facts_transaction;
        if (proof_audit) {
            // A checked narrow source body is not permission to introduce an
            // unproved exception/runtime initializer or thread-local effect.
            std::unordered_set<uint32_t> checked_tls_symbols;
            for(const auto& tls:strict.tls_identities)checked_tls_symbols.insert(tls.symbol);
            for(uint32_t i=0;i<program.symbols.size();++i) {
                const auto& sym=program.symbols[i];
                if((sym.metadata.storage==ir_model::GSM_THREAD_LOCAL&&!checked_tls_symbols.count(i)) || sym.metadata.tls_for!=lowir::kNoId ||
                   sym.metadata.role==ir_model::SR_INIT || sym.metadata.role==ir_model::SR_FINI) {
                    strict.findings.push_back({"CXN0001","runtime initialization or TLS outside native Strict closed runtime scope",sources.begin->name,0,0,true});
                    return strict_result(invocation,strict);
                }
            }
            for(const auto& fn:program.functions) if(fn.body) for(const auto& ins:fn.body->instructions) {
                const auto op=ins.op;
                if(op==lowir::Opcode::Exception || op==lowir::Opcode::ExceptionSelector ||
                   (op>=lowir::Opcode::EhTry && op<=lowir::Opcode::Resume)) {
                    strict.findings.push_back({"CXN0001","exception effect outside native Strict closed runtime scope",sources.begin->name,0,0,true});
                    return strict_result(invocation,strict);
                }
            }
            if(strict.parser_forward) {
                auto& target=strict_pairs.parser.forward.target;
                if(!invocation.parser_import||target.symbol>=program.symbols.size()||
                   program.symbols[target.symbol].detail>=program.functions.size()||
                   program.symbols[target.symbol].kind!=lowir::SymbolKind::FunctionDeclaration) {
                    strict.findings.push_back({"CXN0001","missing lowered parser import",sources.begin->name,0,0,true});
                    return strict_result(invocation,strict);
                }
                target.signature=program.functions[program.symbols[target.symbol].detail].signature;
            }
            check_strict_initialization(program,sources.begin->name,strict,strict_objects,mutable_regions,strict_pairs,invocation.ownership);
            if(strict.parser_forward) {
                if(!strict.parser_cpu||invocation.optimizer.level!=0||!strict.source_accepted()) {
                    strict.findings.push_back({"CXN0001","forwarder requires complete O0 CPU and source proof",sources.begin->name,0,0,true});
                    return strict_result(invocation,strict);
                }
                parser_forward.lowir=&strict_pairs.parser.forwarded.abi;
                parser_forward.provider=&invocation.parser_import->entry;
                stats.parser_forward=&parser_forward;
            }
            if(strict.parser_source) {
                if(!strict.parser_cpu||invocation.optimizer.level!=0||!strict.source_accepted()) {
                    strict.findings.push_back({"CXN0001","parser requires complete O0 CPU and source proof",sources.begin->name,0,0,true});
                    return strict_result(invocation,strict);
                }
                parser_abi.contracts=&strict_pairs.parser.table;
                stats.parser_abi=&parser_abi;
            }
            if(strict.source_accepted())check_strict_integer_functions(program,sources.begin->name,strict,integer_functions,strict_objects);
            if (!strict.source_accepted()) return strict_result(invocation,strict);
            if(strict.integral.source_functions||strict.byte_unit.source_functions) {
                const auto& arithmetic=strict.byte_unit.source_functions?strict_pairs.bytes.abi:strict_pairs.integral.abi;
                if(arithmetic.functions.size()!=strict.functions) {
                    strict.findings.push_back({"CXN0001","incomplete dispatch ABI owners",input->name,0,0,true});
                    return strict_result(invocation,strict);
                }
                stats.arithmetic_abi=&arithmetic;
                for(const auto& row:arithmetic.functions)
                    if(row.divisions)checked_division_symbols.insert(row.symbol);
            }
            if(strict.unexpected_lowir_pending) {
                // Only after the exact earlier preoptimization proof may
                // this one O0 function enter ordinary machine selection.
                // Pending remains true until independent bytes + generic
                // machine/ABI and exact ELF roundtrip have all passed.
                const bool complete=strict.unexpected_lowir_plans==1&&strict.unexpected_lowir_regions==4&&
                    strict.unexpected_lowir_loads==2&&strict.unexpected_lowir_stores==2&&
                    strict.unexpected_lowir_getter_reads==2&&strict.unexpected_lowir_compares==2&&
                    strict.object_memory_regions==4&&strict.object_field_reads==4&&strict.object_field_writes==4&&
                    strict.integer_rule_checks==2&&strict.integer_rule_proved==2&&
                    strict.enum_lowir_comparisons==1&&strict.wide_lowir_comparisons==1&&
                    strict.unexpected_machine_symbol<program.symbols.size()&&strict.functions==1&&
                    invocation.optimizer.level==0;
                if(!complete) {
                    strict.findings.push_back({"CXN0001","unexpected local exact LowIR/CFG/O0 machine prerequisites differ",input->name,0,0,true});
                    return strict_result(invocation,strict);
                }
            }
            if(invocation.provisional_runtime) {
                const auto& ids=strict.provisional_allocation;
                if(!strict.provisional_lowir.covered()) {
                    strict.findings.push_back({"CXN0001","missing provisional allocation LowIR coverage",input->name,0,0,true});
                    return strict_result(invocation,strict);
                }
                stats.provisional_allocation_abi={ids.function,ids.allocate,ids.release};
            }
            const std::unordered_set<uint32_t> checked(strict.runtime_function_indices.begin(),
                                                        strict.runtime_function_indices.end());
            for(uint32_t s=0;s<program.symbols.size();++s)
                if(program.symbols[s].kind==lowir::SymbolKind::FunctionDefinition &&
                   checked.count(program.symbols[s].detail)) {
                    checked_symbols.insert(s);
                    const auto i=integer_functions.find(program.symbols[s].detail);
                    if(i!=integer_functions.end()) {
                        const auto& body=*program.functions[i->first].body;
                        for(const auto& operation:i->second) {
                            const auto& ins=body.instructions[operation.instruction];
                            const auto op=static_cast<lowir::BinaryOp>(ins.sub);
                            if(ins.op==lowir::Opcode::Binary&&(op==lowir::BinaryOp::Div||op==lowir::BinaryOp::Mod||
                               op==lowir::BinaryOp::UDiv||op==lowir::BinaryOp::UMod)) {
                                checked_division_symbols.insert(s);break;
                            }
                        }
                    }
                }
            if(!invocation.compile_facts_output.empty()) {
                facts_transaction=std::make_unique<NativeOutputTransaction>(invocation.compile_facts_output);
                if(!facts_transaction->open() || !cxc::gpu_compile::emit_native_compile_facts(
                    facts_transaction->output(),program,options.source_lex.compile_device,sources.begin->name)) {
                    std::cerr<<"ERROR: cannot stage native compile facts\n";return false;
                }
            }
        } else {
            if (!write_compile_facts(invocation,program,sources.begin->name,options.source_lex.compile_device))
                return false;
            if (invocation.syntax_only) return true;
        }
        if(!invocation.program_facts_output.empty()) {
            if(!program_facts_stage)return false;
            if (!write_dump_file(*program_facts_stage, DumpFileMode::replace,
                    [&](cxc::support::DumpOutput& file) {
                        const auto facts=cxc::gpu_compile::analyze_lowir_facts(program,options.source_lex.compile_device);
                        return cxc::gpu_compile::write_native_program_facts_json(
                            file,program,facts,group_sites,&stats.program_caller_abi);
                    })) return false;
        }
        optimize_unit(program, invocation, eh_model, options.language);
        if(proof_audit) {
            lowir::Diagnostic invalid;
            if(!lowir::validate_constructed_program(program,invalid)) {
                strict.findings.push_back({"CXN0001","invalid LowIR before machine selection: "+lowir::describe(program,invalid),input->name,0,0,true});
                return strict_result(invocation,strict);
            }
            for(uint32_t s=0;s<program.symbols.size();++s) {
                const auto& sym=program.symbols[s];
                if(sym.kind!=lowir::SymbolKind::FunctionDefinition)continue;
                if(!checked_symbols.count(s) || sym.detail>=program.functions.size() || !program.functions[sym.detail].body) {
                    strict.findings.push_back({"CXN0001","machine selection has no checked source definition",input->name,0,0,true});
                    return strict_result(invocation,strict);
                }
                expected_machine_symbols.insert(s);
            }
        }
		if (lowir_output != nullptr)
			return write_unit_lowir(program, streaming ? &definitions : nullptr, *lowir_output);
		object.path = sources.begin->name;
		object.assembly_text = invocation.x86_code.assembly_text;
		if (arm)
		{
			aarch64::CompileStats device_stats;
			aarch64::compile_object(program, object, invocation.optimizer.level, invocation.position_independent,
				nullptr, invocation.function_sections, eh_model == native::EhModel::Host,
				invocation.optimizer.minimize_size, invocation.float_contract == FloatContract::Fast,
				invocation.fixed_x18, invocation.general_regs_only, native_unwind_tables(invocation, options),
				options.source_lex.compile_device, invocation.stats ? &device_stats : nullptr);
			stats.device_leaf_cpu=device_stats.leaf_cpu;
			stats.device_leaf_gpu=device_stats.leaf_gpu;
			stats.device_leaf_fallbacks=device_stats.leaf_fallback;
		}
		else
			builder->finish(object);
        if(!invocation.program_facts_output.empty()) {
            if(!program_facts_stage||proof_audit)return false;
            auto physical=evaluate_native_program_physical_scope(program,object,stats,program_elf_image,true);
            if (!write_dump_file(*program_facts_stage, DumpFileMode::append,
                    [&](cxc::support::DumpOutput& file) {
                        return cxc::gpu_compile::finish_native_program_abi_json(
                            file,stats.program_caller_abi,stats.selected_caller_abi,physical);
                    })) return false;
        }
        if(proof_audit) {
            // Actual retained or pruned range accounting must exhaust the
            // checked selection inputs exactly. No source names or counts
            // substitute for actual function identity.
            auto fail=[&](const std::string& why) {
                strict.findings.push_back({"CXN0001",why,input->name,0,0,true});
                return strict_result(invocation,strict);
            };
            capture_abi_stats(strict,stats);
            strict.machine_mir_instructions=stats.select.mir_instructions;
            strict.machine_pruned_functions=stats.pruned_machine_symbols.size();
            for(const auto& r:stats.retained_machine_ranges)
                if(!expected_machine_symbols.erase(r.lowir_symbol))
                    return fail("retained machine code has no unique checked definition");
            for(auto s:stats.pruned_machine_symbols)
                if(!expected_machine_symbols.erase(s))
                    return fail("pruned machine code has no unique checked definition");
            if(!expected_machine_symbols.empty())
                return fail("machine selection did not account for every checked definition");
            if(strict.abi_functions!=stats.retained_machine_ranges.size()+stats.pruned_machine_symbols.size())
                return fail("native ABI verification did not cover actual selected functions");
            std::unordered_map<uint32_t,const NativeStrictReport::AbiSymbolIdentity*> source_names;
            for(const auto& source:strict.abi_source_symbols)
                if(!source_names.emplace(source.symbol,&source).second)
                    return fail("duplicate checked source ABI symbol identity");
            for(const auto& r:stats.retained_machine_ranges) {
                const auto it=source_names.find(r.lowir_symbol);
                if(it==source_names.end() || r.object_symbol>=object.symbols.size())
                    return fail("emitted object symbol lacks checked typed ABI identity");
                const auto& actual=object.symbols[r.object_symbol];
                const auto& expected=*it->second;
                const auto binding=expected.binding==ir_model::SBM_INTERNAL ? native::object::Binding::Local :
                    (expected.binding==ir_model::SBM_WEAK?native::object::Binding::Weak:native::object::Binding::Global);
                if(actual.name>=object.strings.size() || actual.binding!=binding ||
                   static_cast<uint8_t>(actual.visibility)!=expected.visibility ||
                   expected.name!=object.symbol_name(r.object_symbol))
                    return fail("actual emitted object symbol disagrees with typed ABI name/binding/visibility");
                ++strict.abi_symbol_checks;
                if(expected.kind==1)++strict.abi_mangled_symbols;
                if(expected.kind==2)++strict.abi_c_linkage_symbols;
            }
            strict.validated_abi=true;
            // Match physical local ELF TLS regions and their actual initial bytes
            // to source/LowIR identities before admitting local-exec machine code.
            std::unordered_map<std::string,const NativeStrictReport::TlsIdentity*> tls_by_name;
            std::unordered_map<uint32_t,uint32_t> tls_object_symbols;
            std::unordered_map<uint32_t,bool> tls_unsigned;
            std::unordered_set<uint64_t> tls_locations;
            for(const auto& t:strict.tls_identities)
                if(!tls_by_name.emplace(t.object_name,&t).second)return fail("duplicate typed TLS object name");
            for(uint32_t i=1;i<object.symbols.size();++i) {
                const auto& a=object.symbols[i];
                if(a.type!=native::object::SymbolType::Tls)continue;
                if(a.name>=object.strings.size()||!a.section||a.section>=object.sections.size()||
                   a.binding!=native::object::Binding::Local||a.size!=4||a.value%4)
                    return fail("actual TLS object lacks exact private scalar layout");
                const auto found=tls_by_name.find(std::string(object.symbol_name(i)));
                if(found==tls_by_name.end())return fail("actual TLS symbol has no checked source identity");
                const auto& t=*found->second;const auto& section=object.sections[a.section];
                if(a.value>section.size||section.size-a.value<4||section.align<4||
                   !section.relocations.empty()||a.value>UINT32_MAX||
                   !tls_locations.insert((uint64_t(a.section)<<32)|a.value).second)
                    return fail("invalid or overlapping actual TLS physical region");
                uint32_t bits=0;
                if(section.kind==native::object::SectionKind::TlsData) {
                    if(a.value>section.bytes.size()||section.bytes.size()-a.value<4)return fail("missing actual TLS initial bytes");
                    for(unsigned j=0;j<4;++j)bits|=uint32_t(section.bytes[a.value+j])<<(j*8);
                } else if(section.kind!=native::object::SectionKind::TlsBss)
                    return fail("actual TLS symbol is not in physical local TLS storage");
                if(bits!=t.initial_bits||!tls_object_symbols.emplace(t.symbol,i).second)
                    return fail("actual TLS physical initial bytes differ from checked identity");
                tls_unsigned.emplace(t.symbol,t.unsigned_value);++strict.tls_physical_regions;
            }
            if(strict.tls_physical_regions!=strict.tls_declaration_checks)
                return fail("missing actual private TLS physical storage");
            std::vector<native::NativeStrictTlsMachineAccess> tls_machine_accesses;
            for(const auto& use:strict.tls_uses) {
                const auto i=tls_object_symbols.find(use.symbol);
                if(i==tls_object_symbols.end())return fail("private TLS machine access lacks actual object symbol");
                tls_machine_accesses.push_back({use.function,i->second,tls_unsigned.at(use.symbol),use.reads,use.writes});
            }
            native::NativeAllocationMachineIdentity allocation_machine;
            if(invocation.provisional_runtime) {
                const auto& ids=strict.provisional_allocation;
                allocation_machine.extent=strict.provisional_extent;
                for(const auto& range:stats.retained_machine_ranges)if(range.lowir_symbol==ids.function) {
                    if(allocation_machine.range.lowir_symbol!=UINT32_MAX)return fail("duplicate provisional allocation machine range");
                    allocation_machine.range=range;
                }
                auto actual_external=[&](uint32_t symbol) {
                    if(symbol>=program.symbols.size())return UINT32_MAX;
                    const auto& s=program.symbols[symbol];
                    if(s.kind!=lowir::SymbolKind::FunctionDeclaration||s.metadata.linkage!=ir_model::LLM_C)return UINT32_MAX;
                    const auto name=program.spelling(s.metadata.object?s.metadata.object:s.name);
                    uint32_t found=UINT32_MAX;
                    for(uint32_t i=1;i<object.symbols.size();++i)
                        if(std::string_view(object.symbol_name(i))==name) {
                            if(found!=UINT32_MAX)return UINT32_MAX;
                            found=i;
                        }
                    return found;
                };
                allocation_machine.allocation_symbol=actual_external(ids.allocate);
                allocation_machine.release_symbol=actual_external(ids.release);
                if(allocation_machine.range.lowir_symbol==UINT32_MAX||
                   allocation_machine.allocation_symbol==UINT32_MAX||allocation_machine.release_symbol==UINT32_MAX)
                    return fail("provisional allocation actual object/LowIR external symbol identity missing");
            }
            const auto machine=strict.empty_translation_unit ? check_empty_strict_machine(object,stats,program) :
                strict.parser_forward ? native::ValidateNativeStrictParserForwardMachine(
                    object,stats.retained_machine_ranges,parser_forward) :
                strict.parser_source ? native::ValidateNativeStrictParserMachine(
                    object,stats.retained_machine_ranges,parser_abi.machine) :
                native::ValidateNativeStrictMachine(object,stats.retained_machine_ranges,&checked_division_symbols,
                tls_machine_accesses.empty()?nullptr:&tls_machine_accesses,
                invocation.provisional_runtime?&allocation_machine:nullptr);
            strict.tls_relocation_checks=machine.tls_relocation_checks;
            strict.machine_functions=machine.functions;
            strict.machine_instructions=machine.instructions;
            strict.machine_code_bytes=machine.code_bytes;
            strict.machine_branch_checks=machine.branch_checks;
            strict.machine_relocation_checks=machine.relocation_checks;
            strict.machine_section_checks=machine.section_checks;
            strict.machine_symbol_checks=machine.symbol_checks;
            if(!machine.supported()) {
                std::string message="unsupported native machine proof: "+machine.unsupported;
                if(machine.object_symbol<object.symbols.size())
                    message+=" at "+std::string(object.symbol_name(machine.object_symbol))+" byte "+std::to_string(machine.offset);
                return fail(message);
            }
            if(strict.parser_forward&&(!parser_forward.placed(object)||
                !strict.parser_unit.build_caller(object,stats.retained_machine_ranges,machine,parser_forward.target_object)||
                !strict.parser_machine_proved()||strict.parser_unit.external!=invocation.parser_import->entry.name()))
                return fail("forwarding object differs from its call or verified provider");
            if(strict.parser_source&&(!parser_abi.bound||
                !strict.parser_unit.build(object,parser_abi.machine,stats.retained_machine_ranges,machine)||
                !strict.parser_machine_proved()))
                return fail("physical parser differs from its verified calls, literals or ABI");
            if(strict.byte_unit.source_functions&&!record_byte_machine(object,stats,machine,strict))
                return fail("physical byte unit differs from its checked LowIR and ABI");
            if(strict.integral.source_functions) {
                auto& out=strict.integral;
                out.machine_functions=machine.arithmetic_functions;
                out.machine_aggregate_entries=machine.aggregate_entries;
                out.machine_aggregate_calls=machine.aggregate_calls;
                out.machine_word_outputs=machine.word_outputs;
                out.machine_pair_outputs=machine.pair_outputs;
                out.machine_output_copies=machine.output_copies;
                out.machine_output_stores=machine.output_stores;
                out.machine_divisions=machine.unsigned_divisions;
                out.machine_left_shifts=machine.left_shifts;
                out.machine_right_shifts=machine.right_shifts;
                out.machine_jump_tables=machine.jump_tables;
                out.machine_table_entries=machine.table_entries;
                out.machine_table_padding_bytes=machine.table_padding_bytes;
                out.machine_entries=machine.pair_entries;
                out.machine_arguments=machine.pair_arguments;
                out.machine_results=machine.pair_results;
                out.machine_returns=machine.pair_returns;
                out.machine_copies=machine.pair_copies;
                out.verified=machine.direct_transfer_checks==out.lowir_calls&&
                    machine.transfer_plan_checks==out.lowir_functions&&stats.pruned_machine_symbols.empty();
                if(!strict.integral_machine_proved())
                    return fail("integral operands or transfers differ from their checked owners");
            }
            if(strict.pair.functions&&(!check_strict_pair_machine(strict_pairs,stats.retained_machine_ranges,
               stats.pruned_machine_symbols,machine,strict.pair)||!strict.pair_machine_proved()))
                return fail("pair transfers differ from retained checked LowIR owners");
            if(strict.unexpected_lowir_pending) {
                if(invocation.provisional_runtime||stats.retained_machine_ranges.size()!=1||
                   !stats.pruned_machine_symbols.empty()||strict.abi_functions!=1||!strict.validated_abi||
                   strict.machine_functions!=1||!strict.machine_mir_instructions||
                   stats.retained_machine_ranges[0].lowir_symbol!=strict.unexpected_machine_symbol)
                    return fail("unexpected local physical witness lacks one exact retained scalar function");
                native::NativeUnexpectedLocalMachineIdentity identity;
                identity.range=stats.retained_machine_ranges[0];
                for(unsigned j=0;j<2;++j) {
                    identity.initial[j]=strict.unexpected_machine_initial[j];
                    identity.comparison[j]=strict.unexpected_machine_compare[j];
                }
                for(unsigned j=0;j<3;++j)identity.returns[j]=strict.unexpected_machine_returns[j];
                const auto p=native::check_unexpected_local_machine(object,identity);
                if(!p.covered()||p.instructions!=machine.instructions||p.bytes!=machine.code_bytes||
                   p.branches!=machine.branch_checks)
                    return fail("unexpected local physical machine proof: "+(p.unsupported.empty()?
                        std::string("generic and exact witness totals differ"):p.unsupported));
                ++strict.unexpected_machine_functions;
                strict.unexpected_machine_regions=p.regions;strict.unexpected_machine_loads=p.loads;
                strict.unexpected_machine_stores=p.stores;strict.unexpected_machine_compares=p.compares;
                strict.unexpected_machine_branches=p.branches;strict.unexpected_machine_returns_checked=p.returns;
                strict.unexpected_machine_bytes=p.bytes;strict.unexpected_machine_instructions=p.instructions;
            }
            strict.validated_machine=true;
            std::vector<uint8_t> image;
            std::string error;
            if(invocation.provisional_runtime) {
                if(!native::append_native_runtime_allocation_record(object,allocation_machine,error))
                    return fail("provisional allocation metadata: "+error);
                strict.provisional_machine=true;
            }
            if(!strict_constant_objects(object,strict))
                return fail("constant differs from placed read-only definition");
            native::object::ObjectFile readback;
            const bool constants=strict.byte_unit.source_functions||!strict.boolean_members.empty()||!strict.ordering_values.empty()||!strict.inline_tags.empty()||!strict.inline_constants.empty()||!strict.inline_extents.empty()||!strict.private_masks.empty()||!strict.private_unsigned.empty();
            if(!strict_elf_roundtrip(object,image,error,constants?&readback:nullptr))
                return fail("native ELF verification failed: "+error);
            if(!strict_constant_objects(readback,strict))
                return fail("constant differs from decoded read-only definition");
            strict.inline_constants_verified=strict.inline_constants.size();
            strict.inline_extents_verified=strict.inline_extents.size();
            strict.inline_tags_verified=strict.inline_tags.size();
            strict.ordering_verified=strict.ordering_values.size();
            strict.boolean_members_verified=strict.boolean_members.size();
            strict.private_masks_verified=strict.private_masks.size();
            strict.private_unsigned_verified=strict.private_unsigned.size();
            if(strict.empty_translation_unit) {
                native::object::ObjectFile empty;
                std::vector<uint8_t> reference;
                native::object::encode_elf_object(empty,reference);
                if(reference!=image)return fail("ELF differs from a zero-definition translation unit");
                strict.empty_object=true;
            }
            strict.object_bytes=image.size();
            strict.validated_object=true;
            if(strict.unexpected_lowir_pending) {
                if(strict.unexpected_machine_functions!=1||!strict.validated_machine||
                   !strict.validated_abi||!strict.validated_lowir||image.empty())
                    return fail("unexpected local machine/ABI/ELF proof incomplete");
                strict.unexpected_machine_verified=true;
                strict.unexpected_lowir_pending=false;
            }
            if(invocation.provisional_runtime) {
                native::object::ObjectFile decoded;
                if(!native::object::decode_elf_object(image,decoded,error))return fail(error);
                const auto record=native::read_native_runtime_allocation_record(decoded);
                if(record.status!=native::NativeRuntimeRecordStatus::physical_candidate||
                   record.record.lowir_correlation!=strict.provisional_allocation.function)
                    return fail("actual serialized provisional object obligation mismatch");
                strict.provisional_record=record.record;
                const bool written=write_dump_file(invocation.ownership_facts, DumpFileMode::replace,
                    [&](support::JsonSink& out) {
                        return strict.write_provisional(out,sources.begin->name,invocation.report_original_object,
                            invocation.native_sdk.cstdlib_archive,invocation.provisional_role);
                    });
                if(!written)return fail("cannot stage complete nonfinal runtime obligation receipt");
            } else if(!strict_result(invocation,strict))return false;
            if(auto* exported=invocation.parser_export) {
                if(!strict.accepted()||!strict.parser_source||strict.parser_forward||invocation.parser_import||
                   !strict.parser_machine_proved()||exported->entry.observed())return false;
                exported->entry=native::NativeStrictParserEntry::observe(object,stats);
                if(!exported->entry.observed())return false;
                exported->interface=std::move(strict_pairs.parser.interface);
            }
            if(invocation.parser_import&&!strict.parser_forward)return false;
            if(facts_transaction && !facts_transaction->commit()) {
                std::cerr<<"ERROR: cannot publish native compile facts\n";return false;
            }
            if(invocation.dependencies.mode==MakeDependencies::Mode::SideFile)
                write_side_dependencies(invocation,sources.begin->name,strict_dependencies);
            // The exact bytes just verified are the bytes written; syntax-only
            // performs the real in-memory proof without publishing an object.
            if(strict_elf) *strict_elf=std::move(image);
        }
	}
	// The unit's errors without a source position. An InternalError (a
	// compiler bug, not an error of the program) leaves for the tool to
	// report.
	catch (const PreprocessError& e)
	{
        record_native_diagnostic(invocation,"preprocess",e.what());
		std::cerr << "ERROR: " << input->name << ": " << e.what() << std::endl;
		return expected_collection.provider_pending?finish_expected_collection():false;
	}
	catch (const lower::LoweringError& e)
	{
        record_native_diagnostic(invocation,"lowering",e.what());
		std::cerr << "ERROR: " << input->name << ": " << e.what() << std::endl;
		return false;
	}
	catch (const native::BackendError& e)
	{
        if(invocation.native_strict && strict.source_accepted()) {
            capture_abi_stats(strict,stats);
            strict.findings.push_back({"CXN0001","native machine lowering failed: "+std::string(e.what()),input->name,0,0,true});
            return strict_result(invocation,strict);
        }
        record_native_diagnostic(invocation,"machine",e.what());
		std::cerr << "ERROR: " << input->name << ": " << e.what() << std::endl;
		return false;
	}
	catch (const abi_mangle::EncodingError& e)
	{
        record_native_diagnostic(invocation,"machine",e.what());
		std::cerr << "ERROR: " << input->name << ": " << e.what() << std::endl;
		return false;
	}
	catch (const LimitError& e)
	{
        record_native_diagnostic(invocation,"driver",e.what());
		std::cerr << "ERROR: " << input->name << ": " << e.what() << std::endl;
		return expected_collection.provider_pending?finish_expected_collection():false;
	}
	if (invocation.stats) {
		report_unit(object.path, front_ms, cxc::support::milliseconds_since(start) - front_ms, stats, work, object,lowering.counters());
        sema::report_native_typed_facts_stats(std::cerr,object.path,invocation.typed_facts_result);
    }
	report_census(stats);
	return true;
}

// One serialized LowIR unit (PA33's LowIR object input): read and
// validated, optimized at the invocation's level, then compiled by the same
// object back end as a source's program.
bool compile_lowir_unit(const std::string& path, const Invocation& invocation, native::EhModel eh_model,
	native::object::ObjectFile& object, const std::string* lowir_output)
{
	lowir::Program program;
	std::string error;
	if (!lowir::read_program_files(program, std::vector<std::string>(1, path), error))
	{
		std::cerr << "ERROR: " << error << std::endl;
		return false;
	}
	if (program.explicit_target && program.target != invocation.target)
		throw InvocationError("input and output target profiles differ");
    program.target = invocation.target;
    if (!write_compile_facts(invocation,program,path,invocation.preprocessor.source_lex.compile_device))
        return false;
    if (!target_model::is_aarch64(invocation.target))
        native::recover_jump_thunks(program, eh_model);
	optimize_unit(program, invocation, eh_model, invocation.preprocessor.language);
	if (lowir_output != nullptr)
		return write_unit_lowir(program, nullptr, *lowir_output);
	native::ObjectStats stats;
	stats.clocks = invocation.stats;
	stats.census = invocation.function_census;
	object.path = path;
	object.assembly_text = invocation.x86_code.assembly_text;
	if (target_model::is_aarch64(invocation.target))
	{
		try
		{
			aarch64::CompileStats device_stats;
			aarch64::compile_object(program, object, invocation.optimizer.level, invocation.position_independent,
				nullptr, invocation.function_sections, eh_model == native::EhModel::Host,
				invocation.optimizer.minimize_size, invocation.float_contract == FloatContract::Fast,
				invocation.fixed_x18, invocation.general_regs_only,
				native_unwind_tables(invocation, invocation.preprocessor), invocation.preprocessor.source_lex.compile_device,
				invocation.stats?&device_stats:nullptr);
			if(invocation.stats) std::cerr<<"aarch64 leaf stage: cpu="<<device_stats.leaf_cpu<<" gpu="<<device_stats.leaf_gpu
				<<" fallback="<<device_stats.leaf_fallback<<std::endl;
		}
		catch (const native::BackendError& e)
		{
			throw InvocationError(e.what());
		}
		return true;
	}
	if (!native::compile_object(program, object, error, &stats, eh_model, invocation.optimizer.level,
			invocation.position_independent, invocation.target, invocation.red_zone, invocation.function_sections,
			invocation.x86_code, invocation.preprocessor.source_lex.compile_device))
	{
		std::cerr << "ERROR: " << path << ": " << error << std::endl;
		return false;
	}
	report_census(stats);
	return true;
}

bool compile_input(const Input& input, const Invocation& invocation, native::EhModel eh_model,
	native::object::ObjectFile& object, const std::string* lowir_output = nullptr,
    std::vector<uint8_t>* strict_elf = nullptr)
{
	if (input.kind == Input::Kind::Assembly)
	{
		if (target_model::is_aarch64(invocation.target) && target_model::is_darwin(invocation.target))
			throw InvocationError("integrated AArch64 Mach-O assembly is unavailable");
		const MakeDependencies& dependencies = invocation.dependencies;
		const bool side_file = dependencies.mode == MakeDependencies::Mode::SideFile;
		std::vector<std::string> headers;
		if (!compile_native_assembly(input.name, invocation.preprocessor, invocation.target, object,
				side_file ? &headers : nullptr, dependencies.include_system, invocation.x86_code.code16gcc))
			return false;
		if (side_file)
			write_side_dependencies(invocation, input.name, headers);
		return true;
	}
	return input.kind == Input::Kind::LowIR
		? compile_lowir_unit(input.name, invocation, eh_model, object, lowir_output)
		: compile_native_sources({ &input, &input + 1 }, invocation, eh_model, object, lowir_output,strict_elf);
}

bool regular_file(const std::string& path)
{
#if __STDC_HOSTED__
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode);
#else
	path_identity::Key key;
	return path_identity::read(path, key);
#endif
}

// An output that names one of the inputs would destroy it (host compilers
// refuse too).
void check_output(const Invocation& invocation, const std::string& output)
{
    if(!invocation.native_sdk.root.empty() && output!="-") {
        std::error_code ec;
        const auto lexical=std::filesystem::absolute(output,ec).lexically_normal().generic_string();
        if(ec) throw InvocationError("cannot resolve Native SDK build output");
        const auto physical=std::filesystem::weakly_canonical(output,ec).generic_string();
        const auto inside=[&](const std::string& path) {
            const auto& root=invocation.native_sdk.root;
            return path==root || (path.size()>root.size() && path.compare(0,root.size(),root)==0 && path[root.size()]=='/');
        };
        if(inside(lexical) || (!ec && inside(physical)))
            throw InvocationError("Native SDK installation cannot be a build output");
    }
	path_identity::Key out;
	if (!path_identity::read(output, out))
		return;
	for (const Input& input : invocation.inputs)
	{
		path_identity::Key in;
		if (input.kind != Input::Kind::Library && path_identity::read(input.name, in) && path_identity::equal(in, out))
			throw InvocationError("input file " + input.name + " is the same as the output file");
	}
}

std::string output_name(const std::string& source, const char* suffix)
{
	std::string name = source.substr(source.rfind('/') == std::string::npos ? 0 : source.rfind('/') + 1);
	const size_t dot = name.rfind('.');
	if (dot != std::string::npos && dot != 0)
		name.erase(dot);
	return name + suffix;
}

std::string side_dependencies_path(const Invocation& invocation, const std::string& path)
{
	const auto& output = invocation.output;
	std::string file = invocation.dependencies.file;
	if (file.empty())
	{
		if (output.empty())
			file = output_name(path, ".d");
		else
		{
			const size_t slash = output.rfind('/');
			const size_t prefix = slash == std::string::npos ? 0 : slash + 1;
			file = output.substr(0, prefix) + output_name(output, ".d");
		}
	}
	return file;
}

void write_side_dependencies(
	const Invocation& invocation, const std::string& path, const std::vector<std::string>& headers)
{
	const MakeDependencies& options = invocation.dependencies;
	const std::string source = path == "-" ? std::string() : path;
	const std::string default_target = output_name(path, compile_output_suffix(invocation));
	const std::string& output = invocation.output;
	const std::string& target = output.empty() || invocation.preprocess_only ? default_target : output;
	const std::string file = side_dependencies_path(invocation, path);
	if (file == "-")
	{
		write_make_rule(std::cout, options, target, source, headers);
		if (!std::cout)
			throw InputOutputError("cannot write dependencies to standard output");
		return;
	}
	if (file == output || (!invocation.preprocess_only && file == target))
		throw InvocationError("dependency file is the same as the primary output");
	check_output(invocation, file);
    if (invocation.native_strict) {
        NativeOutputTransaction transaction(file);
        if (!transaction.open()) throw InputOutputError("cannot stage " + file);
        if (!write_dump_stream(transaction.output(), [&](std::ostream& output) {
                write_make_rule(output,options,target,source,headers);
                return bool(output);
            }) || !transaction.commit()) throw InputOutputError("cannot publish " + file);
        return;
    }
	std::ofstream stream(file);
	write_make_rule(stream, options, target, source, headers);
	stream.close();
	if (!stream)
		throw InputOutputError("cannot write " + file);
}

// -c or -S output for an input.
std::string default_output_name(const Invocation& invocation, const Input& input)
{
	if (!invocation.output.empty())
		return invocation.output;
	return output_name(input.name, compile_output_suffix(invocation));
}

// An explicitly selected installed Linux freestanding SDK already
// supplies its own runtime and requires the internal static linker.
// Native objects in that invocation must use its Course EH/runtime ABI
// independently of output spelling, including CX's canonical .o paths.
// The distinct nonselected Host/educational PA object policy remains
// outside this installed freestanding contract.
native::EhModel object_eh_model(const Invocation& invocation,const std::string& output)
{
    if(invocation.target==native::Target::Linux&&invocation.c_environment==CEnvironment::Freestanding&&
       invocation.host_link.internal&&!invocation.native_sdk.root.empty()&&
       (invocation.native_sdk.errno_selected||invocation.native_sdk.stdio_selected||
        invocation.native_sdk.freestanding_headers_selected))
        return native::EhModel::Course;
	return ends_with(output, ".obj") ? native::EhModel::Course : native::EhModel::Host;
}

bool write_native_output(
	const native::object::ObjectFile& object, const std::string& output, const Invocation& invocation)
{
	std::string error;
	const bool written = invocation.x86_code.assembly_text ? native::object::write_elf_assembly(object, output, error)
		: target_model::is_darwin(invocation.target)       ? native::object::write_macho_object(object, output, error)
														   : native::object::write_elf_object(object, output, error);
	if (written)
		return true;
	std::cerr << "ERROR: " << error << std::endl;
    record_native_diagnostic(invocation,"driver",error);
	return false;
}

int compile_lto_object(const Invocation& invocation)
{
	const SourceInputs sources = source_lto_inputs(invocation);
	const std::string& output = invocation.output;
	if (output.empty() || sources.begin != invocation.inputs.data() ||
		sources.end != invocation.inputs.data() + invocation.inputs.size())
		throw InvocationError("-flto=full -c requires source inputs and an explicit -o");
	check_output(invocation, output);
    if(!invocation.program_facts_output.empty()) {
        NativeLinkTransactionFile obj_stage,facts_stage;
        std::string error;
        if(!obj_stage.prepare(output,error)||!facts_stage.prepare(invocation.program_facts_output,error)) {
            std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;
        }
        native::object::ObjectFile obj;
        const auto group_stage=facts_stage.stage();
        std::vector<uint8_t> proved_ordinary_image;
        if(!compile_native_sources(sources,invocation,object_eh_model(invocation,output),obj,nullptr,nullptr,
                &group_stage,&proved_ordinary_image))return EXIT_FAILURE;
        if(proved_ordinary_image.empty()) {
            if(!write_native_output(obj,obj_stage.stage(),invocation))return EXIT_FAILURE;
        }else if(cxc::support::file_bytes::write(obj_stage.stage().c_str(),proved_ordinary_image.data(),proved_ordinary_image.size())
                    !=cxc::support::file_bytes::Status::ok) {
            error="cannot write "+obj_stage.stage();
            std::cerr<<"ERROR: "<<error<<'\n';record_native_diagnostic(invocation,"driver",error);return EXIT_FAILURE;
        }
        if(!obj_stage.publish(error)||!facts_stage.publish(error)) {
            std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;
        }
        obj_stage.commit();facts_stage.commit();return EXIT_SUCCESS;
    }
	native::object::ObjectFile object;
	if (!compile_native_sources(sources, invocation,
			(invocation.x86_code.assembly_text ? native::EhModel::Host : object_eh_model(invocation,output)), object))
		return EXIT_FAILURE;
	return write_native_output(object, output, invocation) ? EXIT_SUCCESS : EXIT_FAILURE;
}

// All provider outputs are private stages until the exact typed interface,
// actual object/ABI/machine proof, and serialized BMI read-back succeed.
// Rollback preserves prior complete regular files on publication failure.
int compile_module_provider(Invocation& invocation)
{
    const auto fail=[](const std::string& e){std::cerr<<"ERROR: "<<e<<'\n';return EXIT_FAILURE;};
    const auto& input=invocation.inputs.front();
    const auto safety_path=invocation.safety_report_output;
    const auto dep_path=invocation.dependency_facts_output;
    const std::vector<std::string> paths={invocation.output,invocation.module_bmi,invocation.module_facts,safety_path,dep_path};
    for(size_t i=0;i<paths.size();++i) {
        if(paths[i].empty())continue;
        check_output(invocation,paths[i]);
        for(size_t j=0;j<i;++j)
            if(!paths[j].empty()&&cxc::gpu_compile::same_compile_facts_path(paths[i],paths[j]))
                return fail("native module provider outputs must be distinct");
    }
    NativeLinkTransactionFile object_stage,bmi_stage,facts_stage,safety_stage,dep_stage;
    std::string error;
    if(!object_stage.prepare(paths[0],error)||!bmi_stage.prepare(paths[1],error)||
       !facts_stage.prepare(paths[2],error)||(!safety_path.empty()&&!safety_stage.prepare(safety_path,error))||
       (!dep_path.empty()&&!dep_stage.prepare(dep_path,error)))
        return fail(error);
    NativeModuleBmi typed;
    NativeTuDependencyFacts dependency_facts;
    if(!dep_path.empty()) {
        invocation.dependency_facts_result=&dependency_facts;
        invocation.report_original_outputs=paths;
    }
    invocation.module_result=&typed;
    if(!safety_path.empty())invocation.safety_report_output=safety_stage.stage();
    native::object::ObjectFile object;
    std::vector<uint8_t> elf;
    const auto& original_object=invocation.report_original_object.empty()?paths[0]:invocation.report_original_object;
    const auto& original_bmi=invocation.module_original_bmi.empty()?paths[1]:invocation.module_original_bmi;
    if(!compile_input(input,invocation,object_eh_model(invocation,original_object),object,nullptr,&elf))return EXIT_FAILURE;
    if(elf.empty())return fail("missing verified native module provider object");
    std::unordered_set<std::string> exports;
    for(const auto& record:typed.exports)exports.insert(record.symbol);
    // The prior Strict object proof has already verified exact emitted
    // semantic identities and real ELF read-back. Check public object
    // definitions against the typed provider export set, not source text.
    using namespace native::object;
    for(uint32_t i=0;i<object.symbols.size();++i) {
        const auto& sym=object.symbols[i];
        if(sym.binding==Binding::Local||sym.type==SymbolType::Section||sym.type==SymbolType::File)continue;
        if(sym.section==kUndefinedSection) return fail("native module provider has an unresolved external symbol");
        if(sym.type!=SymbolType::Function||sym.binding!=Binding::Global||
            sym.visibility!=Visibility::Default||sym.section>=object.sections.size()||
            object.sections[sym.section].kind!=SectionKind::Text||!sym.size||
            exports.erase(std::string(object.symbol_name(i)))!=1)
            return fail("native module provider object exposes a definition outside its typed export set");
    }
    if(!exports.empty())return fail("native module provider object is missing a typed export definition");
    std::vector<uint8_t> image;NativeModuleBmiWork written,read;
    if(!encode_native_module_bmi(typed,image,written,error))return fail(error);
    auto write_bytes=[](const std::string& path,const std::vector<uint8_t>& bytes){
        std::ofstream f(path,std::ios::binary);f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        f.close();return bool(f);
    };
    if(!write_bytes(object_stage.stage(),elf)||!write_bytes(bmi_stage.stage(),image))
        return fail("cannot stage native module provider object or BMI");
    NativeModuleBmi decoded;
    if(!read_native_module_bmi(bmi_stage.stage(),decoded,read,error)||decoded!=typed||
       written.records!=read.records||written.bytes!=read.bytes)
        return fail("native module BMI read-back failed: "+error);
    {
        const bool ok=write_dump_file(facts_stage.stage(), DumpFileMode::replace,
            [&](cxc::support::DumpOutput& f) {
                return write_native_module_bmi_json(f,decoded,read,input.name,original_object,
                    original_bmi,elf.size(),written.records);
            });
        if(!ok)return fail("cannot stage native module provider facts");
    }
    if(invocation.dependency_facts_result) {
        invocation.dependency_facts_result->object=original_object;
        invocation.dependency_facts_result->object_bytes=elf.size();
    }
    if(!dep_path.empty()) {
        std::ofstream f(dep_stage.stage(),std::ios::binary);
        const bool ok=dependency_facts.write(f);
        f<<'\n';f.close();
        if(!ok||!f)return fail("cannot stage Native TU dependency facts");
    }
    if(invocation.batch_registry) {
        if(!invocation.batch_unit)return fail("missing native module batch provider unit");
        invocation.batch_unit->object_bytes=elf.size();
        invocation.batch_unit->bmi_bytes=read.bytes;
        invocation.batch_unit->exports=read.records;
        if(!invocation.batch_registry->add(invocation.module_provider,original_bmi,std::move(decoded),read,error))
            return fail(error);
    }
    if(!object_stage.publish(error)||!bmi_stage.publish(error)||
        (!safety_path.empty()&&!safety_stage.publish(error))||!facts_stage.publish(error)||
        (!dep_path.empty()&&!dep_stage.publish(error)))
        return fail(error);
    object_stage.commit();bmi_stage.commit();facts_stage.commit();
    if(!safety_path.empty())safety_stage.commit();
    if(!dep_path.empty())dep_stage.commit();
    return EXIT_SUCCESS;
}

// Ordinary Native import proves the actual decoded signature, typed name
// resolution and physical object; it does not certify a provider body.
int compile_module_importer(Invocation& invocation)
{
    const auto fail=[&](const std::string& e){std::cerr<<"ERROR: "<<e<<'\n';record_native_diagnostic(invocation,"driver",e);return EXIT_FAILURE;};
    const auto& input=invocation.inputs.front();
    const auto& output=invocation.output;
    const auto& original=invocation.report_original_object.empty()?output:invocation.report_original_object;
    const auto& facts=invocation.module_import_facts;
    check_output(invocation,output);check_output(invocation,facts);
    if(cxc::gpu_compile::same_compile_facts_path(output,facts))
        return fail("native module importer outputs must be distinct");
    for(const auto& map:invocation.module_imports)
        if(cxc::gpu_compile::same_compile_facts_path(map.path,output)||
           cxc::gpu_compile::same_compile_facts_path(map.path,facts))
            return fail("native module importer output aliases a BMI input");
    NativeLinkTransactionFile object_stage,facts_stage;
    std::string error;
    if(!object_stage.prepare(output,error)||!facts_stage.prepare(facts,error))return fail(error);
    NativeModuleImportPlan plan;invocation.module_import_result=&plan;
    native::object::ObjectFile object;
    if(!compile_input(input,invocation,object_eh_model(invocation,original),object))return EXIT_FAILURE;
    if(!plan.semantic.accepted()||plan.semantic.typed_bindings!=plan.records)return fail("missing typed module import proof");
    // Confirm every retained imported object reference uses a real decoded
    // C symbol from the actually selected expression identities. Optimizer
    // elimination is not a proof of execution; actual selected calls are
    // semantic observations, not a physical call census.
    using namespace native::object;
    std::unordered_set<std::string> known;
    std::unordered_set<std::string> lowered(plan.lowered_symbols.begin(),plan.lowered_symbols.end());
    for(const auto& spec:plan.specs)known.insert(spec.record->symbol);
    std::unordered_set<uint32_t> imported_object_symbols;
    for(uint32_t i=0;i<object.symbols.size();++i) {
        const auto& sym=object.symbols[i];
        const std::string name(object.symbol_name(i));
        if(!known.count(name))continue;
        // Ordinary Host .o intentionally serializes an undefined function
        // as STT_NOTYPE. This does not establish a function type: require its
        // independently checked actual typed LowIR declaration and exact ABI
        // representation. Course .obj keeps STT_FUNC.
        const auto expected=object_eh_model(invocation,original)==native::EhModel::Host?
            SymbolType::None:SymbolType::Function;
        if(!lowered.count(name)||sym.section!=kUndefinedSection||sym.binding!=Binding::Global||
           sym.visibility!=Visibility::Default||sym.type!=expected||sym.value!=0||sym.size!=0)
            return fail("native module imported symbol disagrees with its selected typed C ABI declaration");
        imported_object_symbols.insert(i);
    }
    std::unordered_set<uint32_t> witnessed;
    for(const auto& section:object.sections)for(const auto& reloc:section.relocations)
        if(imported_object_symbols.count(reloc.symbol)) {
            if(section.kind!=SectionKind::Text||(reloc.type!=R_X86_64_PC32&&reloc.type!=R_X86_64_PLT32)||
               reloc.addend!=-4||reloc.offset==0||section.bytes.size()<4||reloc.offset>section.bytes.size()-4||
               (section.bytes[reloc.offset-1]!=0xe8&&section.bytes[reloc.offset-1]!=0xe9))
                return fail("native module importer retained an unsupported imported direct call relocation");
            witnessed.insert(reloc.symbol);
        }
    if(witnessed.size()!=imported_object_symbols.size())
        return fail("native module importer retained an imported symbol without a direct call relocation");
    // Same actual ELF encoder/decoder round-trip as prior native object
    // verification. No Strict CFG/ABI/machine/body certificate is claimed.
    std::vector<uint8_t> elf;
    if(!strict_elf_roundtrip(object,elf,error))return fail("native module importer ELF verification failed: "+error);
    {
        std::ofstream f(object_stage.stage(),std::ios::binary);
        f.write(reinterpret_cast<const char*>(elf.data()),elf.size());f.close();
        if(!f)return fail("cannot stage native module importer object");
    }
    {
        std::ofstream f(facts_stage.stage(),std::ios::binary);
        write_native_module_import_facts(f,plan,input.name,original,elf.size());f.close();
        if(!f)return fail("cannot stage native module importer facts");
    }
    if(invocation.dependency_facts_result) {
        invocation.dependency_facts_result->object=original;
        invocation.dependency_facts_result->object_bytes=elf.size();
    }
    if(invocation.batch_unit) {
        invocation.batch_unit->object_bytes=elf.size();
        invocation.batch_unit->import_requests=plan.requests;
        invocation.batch_unit->module_reuses=plan.reuses;
        invocation.batch_unit->bmi_reuses=plan.batch_reuses;
        invocation.batch_unit->typed_bindings=plan.semantic.typed_bindings;
        invocation.batch_unit->imported_calls=plan.semantic.imported_calls;
    }
    if(!object_stage.publish(error)||!facts_stage.publish(error))return fail(error);
    object_stage.commit();facts_stage.commit();return EXIT_SUCCESS;
}

// One actual compiler process, independent semantic graphs and physical
// object/BMI outputs. Publish the entire selected batch only after every
// provider and ordinary importer succeeds. The retained registry owns
// actual validated provider readbacks, not text or supplied assertions.
int compile_module_batch(Invocation& invocation)
{
    const auto start=cxc::support::phase_now();
    const auto fail=[](const std::string& e){std::cerr<<"ERROR: "<<e<<'\n';return EXIT_FAILURE;};
    NativeModuleBatch batch;
    std::string error;
    if(!read_native_module_batch(invocation.module_batch,invocation.module_batch_facts,batch,error))
        return fail(error);
    std::vector<std::string> outputs;
    std::map<std::string,std::string> bmis;
    for(const auto& u:batch.units) {
        outputs.push_back(u.object);outputs.push_back(u.facts);
        if(u.provider){outputs.push_back(u.bmi);outputs.push_back(u.safety);bmis.emplace(u.module,u.bmi);}
    }
    outputs.push_back(invocation.module_batch_facts);
    // Manifest preflight already checked every source/output path and
    // actual file identity. This additionally protects the selected SDK.
    for(const auto& output:outputs)check_output(invocation,output);
    std::vector<std::unique_ptr<NativeLinkTransactionFile>> stages;
    std::map<std::string,size_t> positions;
    for(const auto& output:outputs) {
        auto stage=std::make_unique<NativeLinkTransactionFile>();
        if(!stage->prepare(output,error))return fail(error);
        positions.emplace(output,stages.size());
        stages.push_back(std::move(stage));
    }
    auto private_path=[&](const std::string& output)->const std::string& {
        return stages.at(positions.at(output))->stage();
    };
    NativeModuleBatchRegistry registry;
    invocation.batch_registry=&registry;
    invocation.report_original_outputs=outputs;
    const uint32_t edition=invocation.preprocessor.cxx_edition;
    for(auto& u:batch.units) {
        const auto unit_start=cxc::support::phase_now();
        invocation.inputs={Input{Input::Kind::Source,u.source,false,false}};
        invocation.output=private_path(u.object);
        invocation.report_original_object=u.object;
        invocation.batch_unit=&u;
        invocation.dependency_facts_result=&u.dependency_facts;
        invocation.module_result=nullptr;invocation.module_import_result=nullptr;
        invocation.module_provider.clear();invocation.module_bmi.clear();invocation.module_facts.clear();
        invocation.module_imports.clear();invocation.module_import_facts.clear();
        invocation.safety_report_output.clear();invocation.module_original_bmi.clear();
        invocation.native_strict=u.provider;
        int status;
        if(u.provider) {
            invocation.module_provider=u.module;
            invocation.module_bmi=private_path(u.bmi);
            invocation.module_original_bmi=u.bmi;
            invocation.module_facts=private_path(u.facts);
            invocation.safety_report_output=private_path(u.safety);
            status=compile_module_provider(invocation);
        } else {
            invocation.module_import_facts=private_path(u.facts);
            for(const auto& name:u.imports)invocation.module_imports.push_back({name,bmis.at(name)});
            status=compile_module_importer(invocation);
        }
        if(status!=EXIT_SUCCESS)return status;
        u.elapsed_ns=cxc::support::nanoseconds_since(unit_start);
        if(!u.object_bytes)return fail("native module batch missing actual verified object");
    }
    if(registry.reads()!=batch.providers)return fail("native module batch missing actual provider read-back");
    const auto elapsed=cxc::support::nanoseconds_since(start);
    {
        std::ofstream file(private_path(invocation.module_batch_facts),std::ios::binary);
        write_native_module_batch_facts(file,batch,edition,registry.reads(),registry.records(),registry.bytes(),elapsed);
        file.close();if(!file)return fail("cannot stage native module batch facts");
    }
    for(auto& stage:stages)if(!stage->publish(error))return fail(error);
    for(auto& stage:stages)stage->commit();
    return EXIT_SUCCESS;
}

// Observations use only the ordinary, single-source frontend. They confer
// neither an object identity nor any permission to skip semantic checks.
void validate_native_observation(const Invocation& v)
{
    if(v.native_strict||v.strict_program||!v.ownership_facts.empty()||!v.safety_report_output.empty()||
       !v.program_facts_output.empty()||!v.module_batch.empty()||!v.module_batch_facts.empty()||
       !v.strict_module_manifest.empty()||!v.cpp2_facts_output.empty()||!v.module_file.empty()||
       v.inputs.size()!=1||v.inputs.front().kind!=Input::Kind::Source||v.inputs.front().name=="-"||
       ends_with(v.inputs.front().name,".cpp2")||v.target!=native::Target::Linux||
       v.source_preprocessor(v.inputs.front()).language!=SourceLanguage::Cxx||
       v.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
       v.preprocess_only||v.whole_source_lto||v.emit_lowir||v.x86_code.assembly_text||
       v.dependencies.mode==MakeDependencies::Mode::Only||!v.link_facts_output.empty())
        throw InvocationError("native observations require one ordinary Linux x86-64 CPU C++ source");
    if(v.syntax_only) {
        if(v.compile_only||!v.output.empty()||v.ordinary_module||!v.module_provider.empty()||
           !v.module_imports.empty()||!v.compile_facts_output.empty()||!v.typed_facts_output.empty()||
           !v.diagnostic_facts_output.empty()||!v.dependency_facts_output.empty())
            throw InvocationError("native analysis requires -fsyntax-only without object or module outputs");
    } else if(!v.compile_only||!v.analysis_facts_output.empty()||
              (!v.ordinary_module&&(!v.module_provider.empty()||!v.module_imports.empty())))
        throw InvocationError("native include traces require ordinary -c or -fsyntax-only, analysis requires -fsyntax-only");
}

bool stage_include_trace(const NativeIncludeTrace& trace,const NativeTuDependencyFacts& inputs,
                         const NativeLinkTransactionFile& file)
{
    std::ofstream out(file.stage(),std::ios::binary);
    const bool ok=trace.write(out,inputs,true);
    out<<'\n';
    out.close();
    return ok&&bool(out);
}

int analyze_native_observations(Invocation& v)
{
    const auto& input=v.inputs.front();
    const auto dep=v.dependencies.mode==MakeDependencies::Mode::SideFile?
        side_dependencies_path(v,input.name):std::string{};
    const std::vector<std::string> paths{v.include_trace_output,v.analysis_facts_output,dep};
    for(size_t i=0;i<paths.size();++i) {
        if(paths[i].empty())continue;
        if(paths[i]=="-")throw InvocationError("native observations require regular output files");
        check_output(v,paths[i]);
        for(size_t j=0;j<i;++j)
            if(!paths[j].empty()&&cxc::gpu_compile::same_compile_facts_path(paths[i],paths[j]))
                throw InvocationError("native analysis outputs must be distinct");
    }
    NativeLinkTransactionFile trace_file,report,make_file;
    NativeLinkTransactionFile* files[]={&trace_file,&report,&make_file};
    std::string error;
    for(size_t i=0;i<paths.size();++i)
        if(!paths[i].empty()&&!files[i]->prepare(paths[i],error))throw InvocationError(error);
    if(!dep.empty())v.dependencies.file=make_file.stage();
    v.report_original_outputs=paths;
    NativeTuDependencyFacts fresh_inputs;
    auto& inputs=v.prepared_header?v.prepared_header->inputs:fresh_inputs;
    NativeIncludeTrace trace;
    if(!paths[0].empty())inputs.include_trace=&trace;
    inputs.phases=v.header_phases;
    v.dependency_facts_result=&inputs;
    NativeDiagnosticReport fresh_diagnostics;
    auto& diagnostics=v.prepared_header?v.prepared_header->diagnostics:fresh_diagnostics;
    sema::NativeTypedFactsReport semantic;
    if(!paths[1].empty()) {
        diagnostics.source=input.name;
        v.diagnostic_result=&diagnostics;
        semantic.impact_only=true;
        v.typed_facts_result=&semantic;
    }
    native::object::ObjectFile unused;
    if(!compile_native_sources({&input,&input+1},v,native::EhModel::Host,unused))
        return EXIT_FAILURE;
    if(!v.header_batch.empty() && !inputs.write_batch_delta(v.batch_delta, v.prepared_header ? v.prepared_header->prefix :
           NativeTuDependencyFacts::PrefixCounts{}))
        throw InvocationError("cannot stage analysis input observations");
    if(inputs.include_trace&&!stage_include_trace(trace,inputs,trace_file))
        throw InvocationError("cannot stage native analysis include trace");
    if(!paths[1].empty()) {
        if(!diagnostics.complete()||!inputs.complete)
            throw InvocationError("incomplete native analysis diagnostics or input identities");
        std::ofstream out(report.stage(),std::ios::binary);
        if(v.analysis_completion) {
            // Only attest successful execution for these exact inputs.
            // Bounded semantic samples never authorize a different context.
            const bool eligible=inputs.cacheable()&&!inputs.resource_embed;
            if(eligible&&v.header_batch.empty()) {
                NativeBatchInputs barrier;
                if(!barrier.include_prefix(inputs)||!barrier.current())
                    throw InvocationError("analysis inputs changed before publication");
            }
            out<<"{\"schema\":\"cxc.native-analysis-completion.v1\",\"scope\":\"identical-context-only\","
               <<"\"complete\":true,\"eligible\":"<<(eligible?"true":"false")<<",\"observation\":";
        }
        out<<"{\"schema\":\"cxc.native-analysis.v1\",\"reusable\":false,\"diagnostics\":";
        diagnostics.write(out,true);
        out<<",\"dependencies\":";
        if(!inputs.write_analysis(out))throw InvocationError("cannot stage native analysis inputs");
        out<<",\"semantic\":";
        if(!semantic.write(out))throw InvocationError("cannot stage native analysis observations");
        if(v.analysis_completion)out<<"}";
        out<<"}\n";
        out.close();
        if(!out)throw InvocationError("cannot write native analysis observations");
    }
    for(size_t i=0;i<paths.size();++i)
        if(!paths[i].empty()&&!files[i]->publish(error))throw InvocationError(error);
    for(size_t i=0;i<paths.size();++i)
        if(!paths[i].empty())files[i]->commit();
    return EXIT_SUCCESS;
}

struct StrictPairStaging {
    NativeLinkTransactionFile files[4];
    NativeTuDependencyFacts inputs;
};
int compile_native_reports(Invocation& invocation,bool importer,StrictPairStaging* pending=nullptr,
                           const std::vector<std::string>* joint_outputs=nullptr)
{
    const auto original=invocation.output;
    const auto& input=invocation.inputs.front();
    const auto dep=invocation.dependencies.mode==MakeDependencies::Mode::SideFile?
        side_dependencies_path(invocation,input.name):std::string{};
    // Validate every destination before even reserving sibling staging files.
    const std::vector<std::string> paths={original,invocation.typed_facts_output,invocation.diagnostic_facts_output,
        invocation.safety_report_output,dep,invocation.compile_facts_output,invocation.module_import_facts,invocation.dependency_facts_output,invocation.cpp2_facts_output,
        invocation.provisional_runtime?invocation.ownership_facts:std::string{},
        invocation.ordinary_module?invocation.module_bmi:std::string{},
        invocation.ordinary_module?invocation.module_facts:std::string{},invocation.include_trace_output,
        invocation.module_query_facts,invocation.recheck_facts};
    for(size_t i=0;i<paths.size();++i) {
        if(paths[i].empty())continue;
        if(paths[i]=="-")throw InvocationError("native facts outputs must be regular distinct files");
        check_output(invocation,paths[i]);
        for(size_t j=0;j<i;++j)if(!paths[j].empty()&&cxc::gpu_compile::same_compile_facts_path(paths[i],paths[j]))
            throw InvocationError("native facts outputs must be distinct");
        for(const auto& mapping:invocation.module_imports)
            if(cxc::gpu_compile::same_compile_facts_path(paths[i],mapping.path))
                throw InvocationError("native facts output aliases an imported BMI");
    }
    NativeLinkTransactionFile local[4],typed,dependency,compile_facts,import_facts,cpp2_facts,provisional;
    auto* actions=pending?pending->files:local;
    auto& object=actions[0];auto& diagnostic=actions[1];auto& safety=actions[2];auto& tu_facts=actions[3];
    NativeLinkTransactionFile interface_file,provider_facts,include_events,query_facts,recheck_output;
    NativeLinkTransactionFile* files[]={&object,&typed,&diagnostic,&safety,&dependency,&compile_facts,
        &import_facts,&tu_facts,&cpp2_facts,&provisional,&interface_file,&provider_facts,&include_events,&query_facts,&recheck_output};
    if(pending&&(!joint_outputs||!invocation.native_strict||invocation.prepared_header||importer))return EXIT_FAILURE;
    std::string error;
    for(size_t i=0;i<paths.size();++i)if(!paths[i].empty()&&!files[i]->prepare(paths[i],error)){
        std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;
    }
    sema::NativeTypedFactsReport facts;
    facts.impact_only=invocation.impact_only;
    NativeTuDependencyFacts fresh_actual_inputs;
    auto& actual_inputs=pending?pending->inputs:
        invocation.prepared_header?invocation.prepared_header->inputs:fresh_actual_inputs;
    OrdinaryModuleAction module;
    if(invocation.ordinary_module)invocation.ordinary_action=&module;
    NativeCpp2Translation actual_cpp2;
    if(!paths[8].empty())invocation.cpp2_result=&actual_cpp2;
    NativeIncludeTrace trace;
    if(!invocation.include_trace_output.empty())actual_inputs.include_trace=&trace;
    actual_inputs.phases=invocation.header_phases;
    if(!paths[7].empty()||invocation.ordinary_module||actual_inputs.include_trace||actual_inputs.phases)
        invocation.dependency_facts_result=&actual_inputs;
    NativeDiagnosticReport fresh_diagnostics;
    auto& diagnostics=invocation.prepared_header?invocation.prepared_header->diagnostics:fresh_diagnostics;diagnostics.source=input.name;
    bool alias_invalid=false,strict_rejected=false;
    invocation.report_strict_rejected=&strict_rejected;
    invocation.report_original_outputs=joint_outputs?*joint_outputs:paths;
    invocation.report_original_object=original;
    invocation.report_alias_invalid=&alias_invalid;
    if(!paths[1].empty())invocation.typed_facts_result=&facts;
    if(!paths[2].empty())invocation.diagnostic_result=&diagnostics;
    if(!paths[3].empty())invocation.safety_report_output=safety.stage();
    if(!paths[4].empty()) {
        invocation.dependencies.file=dependency.stage();
        if(invocation.dependencies.targets.empty())invocation.dependencies.targets.push_back(original);
    }
    if(!paths[5].empty())invocation.compile_facts_output=compile_facts.stage();
    if(!invocation.module_query_facts.empty())invocation.module_query_facts=query_facts.stage();
    if(invocation.provisional_runtime)invocation.ownership_facts=provisional.stage();
    bool ok=false;
    try {
        if(importer) {
            invocation.output=object.stage();invocation.module_import_facts=import_facts.stage();
            ok=compile_module_importer(invocation)==EXIT_SUCCESS;
        } else {
            native::object::ObjectFile obj;std::vector<uint8_t> verified;
            ok=compile_input(input,invocation,object_eh_model(invocation,original),obj,nullptr,
                             (invocation.native_strict||invocation.provisional_runtime)?&verified:nullptr);
            if(ok) {
                if(invocation.ordinary_module) {
                    if(!actual_inputs.complete)throw InvocationError("incomplete ordinary module dependencies");
                    if(!invocation.module_provider.empty()) {
                        // Reanalysis is valid for inline definitions, not
                        // unique objects or repeated registration effects.
                        using namespace native::object;
                        for(const auto& symbol:obj.symbols)
                            if(symbol.binding==Binding::Global&&symbol.section!=kUndefinedSection)
                                throw InvocationError("ordinary module provider contains a strong definition");
                        for(const auto& section:obj.sections)
                            if(section.size&&(section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray))
                                throw InvocationError("ordinary module provider contains a dynamic initializer");
                    }
                    if(!strict_elf_roundtrip(obj,verified,error))
                        throw InvocationError("ordinary module ELF round trip failed: "+error);
                    const auto& evidence=invocation.module_provider.empty()?import_facts.stage():provider_facts.stage();
                    if(!module.publish(interface_file.stage(),invocation.module_bmi,evidence,
                                       original,verified.size(),error))throw InvocationError(error);
                    if(invocation.recheck) {
                        auto& proof=invocation.recheck->proof;
                        if(!diagnostics.complete()||!diagnostics.diagnostics.empty()) {
                            if(proof.reused)throw InvocationError("diagnostic drift after ordinary recheck");
                            proof.reject("diagnostics");
                        }
                        if(!proof.stage(recheck_output.stage(),original,verified,actual_inputs))
                            throw InvocationError("ordinary recheck lost an input, object or facts output");
                        if(!proof.second&&proof.baseline.eligible)invocation.recheck->object=std::move(obj);
                    }
                }
                if(invocation.native_strict||invocation.provisional_runtime||invocation.ordinary_module) {
                    std::ofstream f(object.stage(),std::ios::binary);
                    f.write(reinterpret_cast<const char*>(verified.data()),verified.size());f.close();
                    ok=bool(f)&&!verified.empty();
                    if(!ok)record_native_diagnostic(invocation,"driver","cannot stage verified native object");
                } else ok=write_native_output(obj,object.stage(),invocation);
            }
        }
    } catch(const std::exception& e) {
        std::cerr<<"ERROR: "<<e.what()<<'\n';record_native_diagnostic(invocation,"driver",e.what());ok=false;
    }
    if(ok&&!paths[7].empty()) {
        // The outer object is a private staged actual file, even for the
        // nested ordinary importer transaction.
        std::error_code ec;
        if(!invocation.header_batch.empty() && !actual_inputs.write_batch_delta(invocation.batch_delta,
              invocation.prepared_header ? invocation.prepared_header->prefix : NativeTuDependencyFacts::PrefixCounts{}))
            throw InvocationError("cannot stage compile input observations");
        actual_inputs.object=invocation.batch_object.empty() ? original : invocation.batch_object;
        actual_inputs.object_bytes=std::filesystem::file_size(object.stage(),ec);
        std::ofstream f(tu_facts.stage(),std::ios::binary);
        const bool observed=!ec&&actual_inputs.write(f);
        f<<'\n';f.close();ok=observed&&bool(f);
        if(!ok)record_native_diagnostic(invocation,"driver","cannot stage Native TU dependency facts");
    }
    if(ok&&!paths[8].empty()) {
        std::error_code ec;const auto bytes=std::filesystem::file_size(object.stage(),ec);
        std::ofstream f(cpp2_facts.stage(),std::ios::binary);
        ok=!ec&&actual_cpp2.write(f,input.name,original,bytes,invocation.source_preprocessor(input).cxx_edition,invocation.native_strict);
        f<<'\n';f.close();ok=ok&&bool(f);
        if(!ok)record_native_diagnostic(invocation,"driver","cannot stage complete Native Cpp2 facts");
    }
    if(ok&&!paths[1].empty()){
        std::ofstream f(typed.stage(),std::ios::binary);
        ok=facts.write(f);f.close();ok=ok&&bool(f);
        if(!ok){const char* message="cannot stage complete native typed facts";std::cerr<<"ERROR: "<<message<<'\n';record_native_diagnostic(invocation,"driver",message);}
    }
    if(ok&&actual_inputs.include_trace) {
        actual_inputs.object=original;
        ok=stage_include_trace(trace,actual_inputs,include_events);
        if(!ok)record_native_diagnostic(invocation,"driver","cannot stage native include trace");
    }
    if(!diagnostics.complete())ok=false;
    // A rejected pair must leave *both* users' previous output sets intact.
    if(pending&&!ok)return EXIT_FAILURE;
    // Preserve the established Strict failure receipt contract, but never
    // publish an accepted Strict receipt when a later facts stage failed.
    if(!ok&&!alias_invalid&&strict_rejected&&!paths[3].empty()){
        if(!safety.publish(error)){std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;}
        safety.commit();
    }
    if(!paths[2].empty()&&!alias_invalid) {
        // No invented fallback diagnostic. If a failed production path
        // did not expose any real captured error, mark the capture incomplete.
        if(!ok&&diagnostics.complete()&&std::none_of(diagnostics.diagnostics.begin(),diagnostics.diagnostics.end(),
            [](const auto& d){return d.severity=="error";}))++diagnostics.omitted;
        std::ofstream f(diagnostic.stage(),std::ios::binary);
        diagnostics.write(f,ok);f.close();
        if(!f){std::cerr<<"ERROR: cannot stage native diagnostic facts\n";return EXIT_FAILURE;}
        if(!ok) {
            if(!diagnostic.publish(error)){std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;}
            diagnostic.commit();return EXIT_FAILURE;
        }
    }
    if(!ok)return EXIT_FAILURE;
    if(pending)return EXIT_SUCCESS;
    // Facts are admitted only together with the actual successful object.
    // Each rename is reversible until the entire output set is published.
    for(size_t i=0;i<paths.size();++i)if(!paths[i].empty()&&!files[i]->publish(error)){
        std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;
    }
    for(size_t i=0;i<paths.size();++i)if(!paths[i].empty())files[i]->commit();
    return EXIT_SUCCESS;
}

#include "driver/native_strict_parser_pair.inc"

// Exactly two actions, same in-memory invocation, fresh semantic and
// publication transactions. No action or filename is read from stdin.
int compile_ordinary_recheck(Invocation& v) {
    OrdinaryRecheckSession session;
    session.proof.name=v.recheck_private;
    v.recheck=&session;
    const int rc=compile_native_reports(v,false);
    if(rc!=EXIT_SUCCESS)return rc;
    std::cout<<"cxc ordinary recheck ready\n";
    std::cout.flush();
    char mode=0,end=0;
    if(!std::cout||!std::cin.get(mode)||!std::cin.get(end)||mode!='2'||end!='\n')
        throw InvocationError("ordinary recheck expected a second-round marker on stdin");
    session.proof.second=true;
    return compile_native_reports(v,false);
}

void check_ordinary_recheck(const Invocation& v) {
    if(v.recheck_private.empty()&&v.recheck_facts.empty())return;
    const auto& name=v.recheck_private;
    if(name.empty()||name.size()>256||!native_module_name(name)||name.find('.')!=std::string::npos||
       v.recheck_facts.empty()||!v.ordinary_module||!v.header_batch.empty()||!v.module_query_facts.empty()||
       v.header_stats||v.stats||v.trace_includes||v.function_census||!v.include_trace_output.empty()||
       !v.analysis_facts_output.empty()||v.debug_info||v.debug_types||v.debug_optimization||
       v.native_strict||v.strict_program||v.provisional_runtime||v.whole_source_lto||v.optimizer.level!=0||
       !v.compile_only||v.syntax_only||v.preprocess_only||v.inputs.size()!=1||
       v.inputs.front().kind!=Input::Kind::Source||v.inputs.front().name=="-"||ends_with(v.inputs.front().name,".cpp2")||
       v.native_sdk.root.empty()||!v.sdk_cstdlib||v.c_environment!=CEnvironment::Freestanding||
       v.dependencies.mode!=MakeDependencies::Mode::None||v.dependency_facts_output.empty()||
       v.diagnostic_facts_output.empty()||!v.compile_facts_output.empty()||!v.link_facts_output.empty())
        throw InvocationError("ordinary recheck needs a private identifier, facts path and one ordinary selected "
            "Linux x64 -O0 freestanding compile with diagnostic and dependency facts");
}

#include "driver/native_header_batch.inc"

// Wall times are inclusive. Never add the nested intervals to their parent.
// All reports remain observations. They cannot participate in cache admission.
int profile_header_action(Invocation& v)
{
    cxc::support::HeaderPhases phases;
    v.header_phases=&phases;
    cxc::support::ScopedPhase action(&phases.action);
    const int rc=v.syntax_only?analyze_native_observations(v):compile_native_reports(v,false);
    action.finish();
    if(rc!=EXIT_SUCCESS)return rc;
    bool valid=true;
    std::cerr<<"cppgm header stats v1 analysis="<<(v.syntax_only?1:0);
    const auto show=[&](const char* name,const cxc::support::PhaseCounter& c) {
        valid=valid&&c.valid&&c.depth==0;
        std::cerr<<' '<<name<<"_ns="<<c.elapsed<<' '<<name<<"_calls="<<c.calls;
    };
    show("action",phases.action);
    show("parse",phases.frontend);
    show("preprocess",phases.tokens);
    show("lookup",phases.lookup);
    show("read",phases.disk_image);
    show("pinned",phases.sdk_image);
    show("semantic",phases.semantic);
    show("template",phases.instantiation);
    show("lower",phases.lowering);
    std::cerr<<" valid="<<(valid?1:0)<<'\n';
    return rc;
}

// One fresh process owns all source bodies and the only admitted object.
// A report is an observation, never a reusable input or a body certificate.
int compile_strict_program(Invocation& invocation)
{
    const std::vector<std::string> outputs{invocation.output,invocation.safety_report_output,invocation.ownership_facts};
    for(size_t i=0;i<outputs.size();++i) {
        if(outputs[i].empty()||outputs[i]=="-")throw InvocationError("Native Strict program requires distinct regular outputs");
        check_output(invocation,outputs[i]);
        for(size_t j=0;j<i;++j)if(cxc::gpu_compile::same_compile_facts_path(outputs[i],outputs[j]))
            throw InvocationError("Native Strict program output paths must be distinct");
        for(const auto& input:invocation.inputs)if(cxc::gpu_compile::same_compile_facts_path(outputs[i],input.name))
            throw InvocationError("Native Strict program output aliases a source input");
    }
    NativeLinkTransactionFile object,safety,facts;
    NativeLinkTransactionFile* files[]{&object,&safety,&facts};
    std::string error;
    for(size_t i=0;i<outputs.size();++i)if(!files[i]->prepare(outputs[i],error)) {
        std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;
    }
    sema::NativeStrictSummarySet summary;
    invocation.ownership=&summary;
    invocation.report_original_outputs=outputs;
    invocation.safety_report_output=safety.stage();
    bool rejected=false,alias_invalid=false;
    invocation.report_strict_rejected=&rejected;invocation.report_alias_invalid=&alias_invalid;
    native::object::ObjectFile obj;std::vector<uint8_t> verified;
    NativeProgramGroupedOwnership grouped;
    bool ok=compile_native_sources({invocation.inputs.data(),invocation.inputs.data()+invocation.inputs.size()},
                                  invocation,object_eh_model(invocation,outputs[0]),obj,nullptr,&verified,nullptr,nullptr,&grouped);
    if(!ok) {
        if(rejected&&!alias_invalid) {
            if(!safety.publish(error)){std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;}
            safety.commit();
        }
        return EXIT_FAILURE;
    }
    if(verified.empty())return EXIT_FAILURE;
    if(grouped.observed()) {
        if(invocation.module_program||invocation.provisional_runtime||invocation.inputs.size()!=2||
           invocation.exceptions!=SourceExceptions::Disabled||grouped.bytes()!=verified.size()||
           summary.units||!summary.functions.empty())return EXIT_FAILURE;
    }else if(summary.units!=invocation.inputs.size()||summary.functions.empty())return EXIT_FAILURE;
    if(invocation.module_program && (invocation.module_program->registry.reads()!=invocation.module_program->providers ||
       invocation.module_program->calls+invocation.module_program->support_calls!=summary.cross_edges ||
       invocation.module_program->used_support_units.size()!=invocation.module_program->support_units)) {
        std::cerr<<"ERROR: Strict module program actual import/support call edges or used support units disagree with checked combined source proof\n";
        return EXIT_FAILURE;
    }
    std::ofstream image(object.stage(),std::ios::binary);
    image.write(reinterpret_cast<const char*>(verified.data()),verified.size());image.close();
    if(!image)return EXIT_FAILURE;
    if(grouped.observed()) {
        const std::array<std::string,2> ordered{invocation.inputs[0].name,invocation.inputs[1].name};
        if (!write_dump_file(facts.stage(), DumpFileMode::replace, [&](support::JsonSink& out) {
                return grouped.write(out,ordered,unsigned(invocation.preprocessor.cxx_edition),outputs[0],verified.size());
            })) return EXIT_FAILURE;
    }else {
    std::ofstream out(facts.stage(),std::ios::binary);
    const auto quote=[&](const std::string& value){support::write_json_string(out,value);};
    out<<"{\"schema\":\"cxc.native-ownership-facts.v1\",\"scope\":\"native-interprocedural-ownership-v1\",\"accepted\":true,"
        "\"target\":\"linux-x64\",\"cxxEdition\":"<<unsigned(invocation.preprocessor.cxx_edition)
       <<",\"bodySafety\":\"proved-closed-source\",\"object\":";quote(outputs[0]);
    out<<",\"objectBytes\":"<<verified.size()<<",\"sources\":[";
    for(size_t i=0;i<invocation.inputs.size();++i){if(i)out<<',';quote(invocation.inputs[i].name);}
    out<<"],\"functions\":[";
    for(size_t i=0;i<summary.functions.size();++i) {
        if(i)out<<',';
        const auto& f=summary.functions[i];
        out<<"{\"symbolId\":"<<f.symbol<<",\"unitIndex\":"<<f.unit<<",\"name\":";quote(f.name);
        out<<",\"result\":"<<unsigned(f.signature.result)<<",\"parameters\":[";
        for(size_t j=0;j<f.signature.parameters.size();++j){if(j)out<<',';out<<unsigned(f.signature.parameters[j]);}
        out<<"],\"noexcept\":"<<(f.signature.nothrow?"true":"false")<<'}';
    }
    out<<"],\"edges\":[";
    for(size_t i=0;i<summary.edges.size();++i){if(i)out<<',';out<<"{\"caller\":"<<summary.edges[i].caller<<",\"callee\":"<<summary.edges[i].callee<<'}';}
    out<<"],\"work\":{\"translationUnits\":"<<summary.units<<",\"functions\":"<<summary.functions.size()
       <<",\"edges\":"<<summary.edges.size()<<",\"crossUnitEdges\":"<<summary.cross_edges
       <<",\"summaryBuilds\":"<<summary.functions.size()<<",\"summaryReuses\":"<<summary.reuses
       <<",\"borrowParameterChecks\":"<<summary.borrow_params<<",\"borrowArgumentChecks\":"<<summary.borrow_args
       <<",\"borrowForwardChecks\":"<<summary.borrow_forward<<",\"borrowReadChecks\":"<<summary.borrow_reads<<'}';
    if(invocation.module_program) {
        const auto& group=*invocation.module_program;
        out<<",\"moduleProgram\":{\"scope\":\"native-strict-module-program-v1\",\"manifestBytes\":"<<group.manifest_bytes
           <<",\"providerUnits\":"<<group.providers<<",\"importerUnits\":"<<group.units.size()-group.providers-group.support_units
           <<",\"interfaceReads\":"<<group.registry.reads()<<",\"interfaceRecords\":"<<group.registry.records()
           <<",\"interfaceBytes\":"<<group.registry.bytes()<<",\"typedBindings\":"<<group.bindings
           <<",\"importedCalls\":"<<group.calls<<",\"interfaceReuses\":"<<group.reuses
           <<",\"chainScope\":\"native-strict-module-chain-v1\",\"providerImportEdges\":"<<group.provider_import_edges
           <<",\"providerImportedCalls\":"<<group.provider_import_calls;
        if(group.source_groups)out<<",\"groupScope\":\"native-strict-module-source-groups-v1\",\"supportUnits\":"<<group.support_units
           <<",\"supportBindings\":"<<group.support_bindings<<",\"supportCalls\":"<<group.support_calls;
        out<<",\"units\":[";
        for(size_t i=0;i<group.units.size();++i) {
            if(i)out<<',';const auto& u=group.units[i];
            out<<"{\"kind\":\""<<(u.support?"support":u.provider?"provider":"importer")<<"\",\"source\":";quote(u.source);
            out<<",\"module\":";quote(u.module);
            if(group.source_groups){out<<",\"package\":";quote(u.package);
                out<<",\"supportBindings\":"<<u.support_bindings<<",\"supportCalls\":"<<u.support_calls
                   <<",\"supportFunctions\":"<<u.support_functions;}
            out<<",\"imports\":[";
            for(size_t j=0;j<u.imports.size();++j){if(j)out<<',';quote(u.imports[j]);}
            out<<"],\"interfaceRecords\":"<<u.records<<",\"interfaceBytes\":"<<u.bytes
               <<",\"typedBindings\":"<<u.bindings<<",\"importedCalls\":"<<u.calls<<",\"interfaceReuses\":"<<u.reuses<<'}';
        }
        out<<"]}";
    }
    out<<"}\n";
    out.close();if(!out)return EXIT_FAILURE;
    }
    for(auto* f:files)if(!f->publish(error)){std::cerr<<"ERROR: "<<error<<'\n';return EXIT_FAILURE;}
    for(auto* f:files)f->commit();
    return EXIT_SUCCESS;
}

// Libraries are link inputs: -c compiles the sources and ignores them.
int compile_mode(const Invocation& invocation)
{
	if (invocation.whole_source_lto)
		return compile_lto_object(invocation);
	size_t sources = 0;
	for (const Input& input : invocation.inputs)
		sources += input.kind != Input::Kind::Library ? 1 : 0;
	if (sources != 1 && !invocation.output.empty())
		throw InvocationError("cannot specify -o with -c and several inputs");
	for (const Input& input : invocation.inputs)
	{
		if (input.kind == Input::Kind::Library)
			continue;
		if (input.kind == Input::Kind::Object)
			throw InvocationError("-c needs source, assembly or LowIR inputs: " + input.name);
		native::object::ObjectFile object;
		const std::string output = default_output_name(invocation, input);
		if (invocation.emit_lowir)
		{
			check_output(invocation, output);
			// (Lowered as a host object is, whatever the output's name.)
			if (!compile_input(input, invocation, native::EhModel::Host, object, &output))
				return EXIT_FAILURE;
			continue;
		}
        std::vector<uint8_t> strict_elf;
        if (!compile_input(input, invocation,
                (invocation.x86_code.assembly_text ? native::EhModel::Host : object_eh_model(invocation,output)), object,
                nullptr, invocation.native_strict ? &strict_elf : nullptr))
            return EXIT_FAILURE;

		check_output(invocation, output);
        if(invocation.native_strict) {
            NativeOutputTransaction transaction(output);
            if(strict_elf.empty() || !transaction.open()) {
                std::cerr<<"ERROR: cannot stage verified ELF "<<output<<'\n';return EXIT_FAILURE;
            }
            transaction.output().write(reinterpret_cast<const char*>(strict_elf.data()),strict_elf.size());
            if(!transaction.commit()) {
                std::cerr<<"ERROR: cannot publish verified ELF "<<output<<'\n';return EXIT_FAILURE;
            }
        } else if (!write_native_output(object, output, invocation))
			return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}

// -l<name>: lib<name>.o or lib<name>.obj in the first -L directory that has one.
std::string find_library(const Invocation& invocation, const std::string& name)
{
	for (const std::string& directory : invocation.library_paths)
	{
		const std::string base = directory + (ends_with(directory, "/") ? "" : "/") + "lib" + name;
		for (const char* suffix : { ".o", ".obj", ".a" })
		{
			if ((std::string(suffix) != ".a" || target_model::is_wasm(invocation.target) ||
					target_model::is_aarch64(invocation.target)) &&
				regular_file(base + suffix))
				return base + suffix;
		}
	}
	throw InvocationError("library not found: -l" + name);
}

int host_link_mode(const Invocation& invocation)
{
	const std::string output = invocation.output.empty() ? "a.out" : invocation.output;
	check_output(invocation, output);
	std::vector<std::string> command = host_link_command();
	// Ordinary Linux -c objects may have absolute relocations. Use a PIE
	// link when the caller asks for it.
	if (!target_model::is_darwin(invocation.target) && !invocation.host_link.shared && invocation.host_link.pie == 0)
		command.emplace_back("-no-pie");
	if (invocation.pthread)
		command.emplace_back("-pthread");
	if (invocation.no_startfiles && invocation.no_standard_libraries)
		command.emplace_back("-nostdlib");
	else if (invocation.no_standard_libraries)
		command.emplace_back("-nodefaultlibs");
	else if (invocation.no_startfiles)
		command.emplace_back("-nostartfiles");
	for (const std::string& directory : invocation.library_paths)
		command.push_back("-L" + directory);
	command.emplace_back("-o");
	command.push_back(output);

	const Input* begin = invocation.inputs.data();
	const Input* end = begin + invocation.inputs.size();
	const SourceInputs sources = source_lto_inputs(invocation);
	const auto& options = invocation.host_link.arguments;
	size_t option = 0;
	const auto append_options = [&](size_t before) {
		while (option < options.size() && options[option].before_input == before)
			command.push_back(options[option++].value);
	};
	HostLinkObjects temporary;
	for (const Input* next = begin; next != end;)
	{
		append_options(next - begin);
		const Input& input = *next;
		if (input.kind == Input::Kind::Object || input.kind == Input::Kind::Library)
		{
			command.push_back(input.kind == Input::Kind::Library ? "-l" + input.name : input.name);
			++next;
			continue;
		}
		native::object::ObjectFile object;
		if (next == sources.begin)
		{
			if (option < options.size() && options[option].before_input < static_cast<size_t>(sources.end - begin))
				throw InvocationError("-flto=full cannot combine sources separated by link flags");
			if (!compile_native_sources(sources, invocation, native::EhModel::Host, object))
				return EXIT_FAILURE;
			next = sources.end;
		}
		else
		{
			if (!compile_input(input, invocation, native::EhModel::Host, object))
				return EXIT_FAILURE;
			++next;
		}
		const std::string& path = temporary.add();
		if (!write_native_output(object, path, invocation))
			return EXIT_FAILURE;
		command.push_back(path);
	}
	append_options(invocation.inputs.size());
	return run_host_linker(command);
}

int link_mode(const Invocation& invocation)
{
	const std::string output = invocation.output.empty() ? "a.out" : invocation.output;
	check_output(invocation, output);
	std::vector<native::object::ObjectFile> objects;
	objects.reserve(invocation.inputs.size() + 2);
	native::LinkStats stats;
    native::link::ArchiveSelectionState archive_selection;
    uint32_t obligation_cstdlib_begin=UINT32_MAX,obligation_cstdlib_end=UINT32_MAX;
    uint32_t obligation_stdio_begin=UINT32_MAX,obligation_stdio_end=UINT32_MAX;
    std::size_t obligation_user_inputs=0;
    bool obligation_only_objects=true;
	auto relocation_device = native::link::RelocationDevice::cpu;
	if (invocation.preprocessor.source_lex.compile_device == cxc::gpu_compile::Device::gpu)
		relocation_device = native::link::RelocationDevice::gpu;
	else if (invocation.preprocessor.source_lex.compile_device == cxc::gpu_compile::Device::automatic)
		relocation_device = native::link::RelocationDevice::automatic;
#if CPPGM_TELEMETRY_ENABLED
	auto print_archives = [&]() {
		if (!invocation.stats || relocation_device == native::link::RelocationDevice::cpu) return;
		for (const auto& batch : stats.device_archive_batches)
			std::cerr << "cppgm archive dispatch: archive=" << batch.path << " format=" << batch.format
				<< " index_offset_bits=" << batch.index_offset_bits
				<< " requested=" << (batch.requested == native::link::RelocationDevice::gpu ? "gpu" : "auto")
				<< " device=" << (!batch.completed ? "none" : batch.cpu_queries && batch.gpu_queries ? "mixed" :
					batch.gpu_queries ? "gpu" : batch.cpu_queries || batch.original_cpu_queries ? "cpu" : "none")
				<< " eligible=" << batch.eligible << " attempted=" << batch.attempted << " completed=" << batch.completed
				<< " fallback=" << batch.fallback << " candidates=" << batch.candidates << " queries=" << batch.queries
				<< " cpu_queries=" << batch.cpu_queries << " gpu_queries=" << batch.gpu_queries
				<< " original_cpu_queries=" << batch.original_cpu_queries << " selected_members=" << batch.selected_members
				<< " rounds=" << batch.rounds << " reason=" << batch.reason << std::endl;
	};
#endif
	const auto eh_model = invocation.target == native::Target::AArch64MacOS ? native::EhModel::Host
																			: native::EhModel::Course;
	const SourceInputs sources = source_lto_inputs(invocation);
	const Input* end = invocation.inputs.data() + invocation.inputs.size();
	for (const Input* next = invocation.inputs.data(); next != end;)
	{
		if (next == sources.begin)
		{
            obligation_only_objects=false;
			objects.emplace_back();
			if (!compile_native_sources(sources, invocation, eh_model, objects.back())) {
#if CPPGM_TELEMETRY_ENABLED
				print_archives();
#endif
				return EXIT_FAILURE;
			}
			next = sources.end;
			continue;
		}
		const Input& input = *next++;
        const bool selected=input.sdk_runtime||input.sdk_system||input.sdk_network||input.sdk_errno||
            input.sdk_stdio||input.sdk_cstdlib||input.sdk_output||input.sdk_functional||
            input.sdk_platform||input.sdk_process||input.sdk_memory||input.sdk_stdexcept||
            input.sdk_worker||input.sdk_system_error||input.sdk_fs_paths;
        if(!selected){++obligation_user_inputs;obligation_only_objects &= input.kind==Input::Kind::Object;}
		if (input.kind == Input::Kind::Source || input.kind == Input::Kind::LowIR ||
			input.kind == Input::Kind::Assembly)
		{
			objects.emplace_back();
			if (!compile_input(input, invocation, eh_model, objects.back())) {
#if CPPGM_TELEMETRY_ENABLED
				print_archives();
#endif
				return EXIT_FAILURE;
			}
			continue;
		}
		const std::string path = input.kind == Input::Kind::Library ? find_library(invocation, input.name) : input.name;
        if(!invocation.native_sdk.root.empty() && !input.sdk_runtime &&
           cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.runtime_archive))
            throw InvocationError("Native SDK runtime archive is already selected by --sysroot");
        if(invocation.sdk_system && !input.sdk_system &&
           cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.system_archive))
            throw InvocationError("Native system archive is already selected by SDK component");
        if(invocation.sdk_network && !input.sdk_network &&
           cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.network_archive))
            throw InvocationError("Native network archive is already selected by SDK component");
        if(invocation.sdk_errno && !input.sdk_errno && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.errno_archive))
            throw InvocationError("Native freestanding errno archive is already selected by SDK component");
        if(invocation.sdk_stdio && !input.sdk_stdio && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.stdio_archive))
            throw InvocationError("Native freestanding stdio archive is already selected by SDK component");
        if(invocation.sdk_cstdlib && !input.sdk_cstdlib && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.cstdlib_archive))
            throw InvocationError("Native freestanding cstdlib archive is already selected by SDK component");
        if(invocation.sdk_memory && !input.sdk_memory && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.memory_archive))
            throw InvocationError("Native freestanding memory archive is already selected by SDK component");
        if(invocation.sdk_stdexcept && !input.sdk_stdexcept && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.stdexcept_archive))
            throw InvocationError("Native freestanding stdexcept archive is already selected by SDK component");
        if(invocation.sdk_worker && !input.sdk_worker && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.worker_archive))
            throw InvocationError("Native freestanding worker archive is already selected by SDK component");
        if(invocation.sdk_system_error && !input.sdk_system_error && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.system_error_archive))
            throw InvocationError("Native freestanding system_error archive is already selected by SDK component");
        if(invocation.sdk_fs_paths && !input.sdk_fs_paths && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.fs_paths_archive))
            throw InvocationError("Native freestanding fs_paths archive is already selected by SDK component");
        if(invocation.sdk_process && !input.sdk_process && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.process_archive))
            throw InvocationError("Native freestanding process archive is already selected by SDK component");
        if(invocation.sdk_platform && !input.sdk_platform && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.platform_archive))
            throw InvocationError("Native freestanding platform archive is already selected by SDK component");
        if(invocation.sdk_functional && !input.sdk_functional && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.functional_archive))
            throw InvocationError("Native freestanding functional archive is already selected by SDK component");
        if(invocation.sdk_output && !input.sdk_output && cxc::gpu_compile::same_compile_facts_path(path,invocation.native_sdk.output_archive))
            throw InvocationError("Native freestanding output archive is already selected by SDK component");
        if (cxc::gpu_compile::same_compile_facts_path(path,output))
            throw InvocationError("link output path is the same as a linker input");
        if (!invocation.link_facts_output.empty() &&
            cxc::gpu_compile::same_compile_facts_path(path, invocation.link_facts_output))
            throw InvocationError("link facts path is the same as a linker input");
		std::string error;
		bool loaded;
		if (invocation.target == native::Target::Linux || target_model::is_aarch64(invocation.target))
		{
			native::link::ArchiveDeviceBatch archive;
            const auto append_begin=objects.size();
			loaded = native::link::read_link_input(path, objects, error, invocation.target, !invocation.no_startfiles,
			    relocation_device, &archive,
                invocation.target==native::Target::Linux && relocation_device==native::link::RelocationDevice::cpu ? &archive_selection : nullptr,
                input.sdk_runtime?&invocation.native_sdk.archive_image:input.sdk_system?&invocation.native_sdk.system_archive_image:input.sdk_network?&invocation.native_sdk.network_archive_image:input.sdk_errno?&invocation.native_sdk.errno_archive_image:input.sdk_stdio?&invocation.native_sdk.stdio_archive_image:input.sdk_cstdlib?&invocation.native_sdk.cstdlib_archive_image:input.sdk_output?&invocation.native_sdk.output_archive_image:input.sdk_functional?&invocation.native_sdk.functional_archive_image:input.sdk_platform?&invocation.native_sdk.platform_archive_image:input.sdk_process?&invocation.native_sdk.process_archive_image:input.sdk_memory?&invocation.native_sdk.memory_archive_image:input.sdk_stdexcept?&invocation.native_sdk.stdexcept_archive_image:input.sdk_worker?&invocation.native_sdk.worker_archive_image:input.sdk_system_error?&invocation.native_sdk.system_error_archive_image:input.sdk_fs_paths?&invocation.native_sdk.fs_paths_archive_image:nullptr,
                input.sdk_cstdlib && !invocation.shared_inputs.libraries.empty());
			if (archive.archive)
			{
                if(input.sdk_memory) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.memory_archive_members)
                        throw InvocationError("actual Native freestanding memory archive member closure differs");
                    stats.sdk_memory_archive=invocation.native_sdk.memory_archive;
                    stats.sdk_memory_members_decoded=archive.member_decodes;
                    stats.sdk_memory_members_selected=archive.selected_members;
                }
                if(input.sdk_stdexcept) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.stdexcept_archive_members)
                        throw InvocationError("actual Native freestanding stdexcept archive member closure differs");
                    stats.sdk_stdexcept_archive=invocation.native_sdk.stdexcept_archive;
                    stats.sdk_stdexcept_members_decoded=archive.member_decodes;
                    stats.sdk_stdexcept_members_selected=archive.selected_members;
                }
                if(input.sdk_worker) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.worker_archive_members)
                        throw InvocationError("actual Native freestanding worker archive member closure differs");
                    stats.sdk_worker_archive=invocation.native_sdk.worker_archive;
                    stats.sdk_worker_members_decoded=archive.member_decodes;
                    stats.sdk_worker_members_selected=archive.selected_members;
                }
                if(input.sdk_system_error) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.system_error_archive_members)
                        throw InvocationError("actual Native freestanding system_error archive member closure differs");
                    stats.sdk_system_error_archive=invocation.native_sdk.system_error_archive;
                    stats.sdk_system_error_members_decoded=archive.member_decodes;
                    stats.sdk_system_error_members_selected=archive.selected_members;
                }

                if(input.sdk_fs_paths) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.fs_paths_archive_members)
                        throw InvocationError("actual Native freestanding fs_paths archive member closure differs");
                    stats.sdk_fs_paths_archive=invocation.native_sdk.fs_paths_archive;
                    stats.sdk_fs_paths_members_decoded=archive.member_decodes;
                    stats.sdk_fs_paths_members_selected=archive.selected_members;
                }

                if(input.sdk_process) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.process_archive_members)
                        throw InvocationError("actual Native freestanding process archive member closure differs");
                    stats.sdk_process_archive=invocation.native_sdk.process_archive;
                    stats.sdk_process_members_decoded=archive.member_decodes;
                    stats.sdk_process_members_selected=archive.selected_members;
                }
                if(input.sdk_platform) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.platform_archive_members)
                        throw InvocationError("actual Native freestanding platform archive member closure differs");
                    stats.sdk_platform_archive=invocation.native_sdk.platform_archive;
                    stats.sdk_platform_members_decoded=archive.member_decodes;
                    stats.sdk_platform_members_selected=archive.selected_members;
                }
                if(input.sdk_functional) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.functional_archive_members)
                        throw InvocationError("actual Native freestanding functional archive member closure differs");
                    stats.sdk_functional_archive=invocation.native_sdk.functional_archive;
                    stats.sdk_functional_members_decoded=archive.member_decodes;
                    stats.sdk_functional_members_selected=archive.selected_members;
                }
                if(input.sdk_output) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.output_archive_members)
                        throw InvocationError("actual Native freestanding output archive member closure differs");
                    stats.sdk_output_archive=invocation.native_sdk.output_archive;
                    stats.sdk_output_members_decoded=archive.member_decodes;
                    stats.sdk_output_members_selected=archive.selected_members;
                }
                if(input.sdk_cstdlib) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.cstdlib_archive_members)
                        throw InvocationError("actual Native freestanding cstdlib archive member closure differs");
                    if(append_begin>UINT32_MAX || objects.size()>UINT32_MAX ||
                       obligation_cstdlib_begin!=UINT32_MAX)
                        throw InvocationError("duplicate or oversized selected cstdlib object interval");
                    obligation_cstdlib_begin=static_cast<uint32_t>(append_begin);
                    obligation_cstdlib_end=static_cast<uint32_t>(objects.size());
                    stats.sdk_cstdlib_archive=invocation.native_sdk.cstdlib_archive;
                    stats.sdk_cstdlib_members_decoded=archive.member_decodes;
                    stats.sdk_cstdlib_members_selected=archive.selected_members;
                }
                if(input.sdk_stdio) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.stdio_archive_members)
                        throw InvocationError("actual Native freestanding stdio archive member closure differs");
                    if(append_begin>UINT32_MAX || objects.size()>UINT32_MAX ||
                       obligation_stdio_begin!=UINT32_MAX)
                        throw InvocationError("duplicate or oversized selected stdio object interval");
                    obligation_stdio_begin=static_cast<uint32_t>(append_begin);
                    obligation_stdio_end=static_cast<uint32_t>(objects.size());
                    stats.sdk_stdio_archive=invocation.native_sdk.stdio_archive;
                    stats.sdk_stdio_members_decoded=archive.member_decodes;
                    stats.sdk_stdio_members_selected=archive.selected_members;
                }
                if(input.sdk_errno) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.errno_archive_members)
                        throw InvocationError("actual Native freestanding errno archive member closure differs");
                    stats.sdk_errno_archive=invocation.native_sdk.errno_archive;
                    stats.sdk_errno_members_decoded=archive.member_decodes;
                    stats.sdk_errno_members_selected=archive.selected_members;
                }
                if(input.sdk_network) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.network_archive_members)
                        throw InvocationError("actual Native network archive member closure differs");
                    stats.sdk_network_archive=invocation.native_sdk.network_archive;
                    stats.sdk_network_members_decoded=archive.member_decodes;
                    stats.sdk_network_members_selected=archive.selected_members;
                }
                if(input.sdk_system) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.system_archive_members)
                        throw InvocationError("actual Native system archive member closure differs");
                    stats.sdk_system_archive=invocation.native_sdk.system_archive;
                    stats.sdk_system_members_decoded=archive.member_decodes;
                    stats.sdk_system_members_selected=archive.selected_members;
                }
                if(input.sdk_runtime) {
                    if(!loaded || archive.member_decodes!=invocation.native_sdk.archive_members)
                        throw InvocationError("actual Native SDK runtime archive member closure differs");
                    stats.sdk_root=invocation.native_sdk.root;
                    stats.sdk_sysroot=invocation.native_sdk.sysroot;
                    stats.sdk_runtime_archive=invocation.native_sdk.runtime_archive;
                    stats.sdk_runtime_members_decoded=archive.member_decodes;
                    stats.sdk_runtime_members_selected=archive.selected_members;
                }
                ++stats.archive_inputs;
                stats.archive_member_decodes+=archive.member_decodes;
                stats.archive_prior_object_visits+=archive.prior_object_visits;
                stats.archive_prior_symbol_visits+=archive.prior_symbol_visits;
                stats.archive_selected_symbol_visits+=archive.selected_symbol_visits;
                stats.archive_wanted_visits+=archive.wanted_visits;
                stats.archive_index_lookups+=archive.index_lookups;
                stats.archive_index_hits+=archive.index_hits;
                stats.archive_synthetic_main_moves+=archive.synthetic_main_moves;
				stats.device_archive_cpu_queries += archive.cpu_queries;
				stats.device_archive_gpu_queries += archive.gpu_queries;
				stats.device_archive_candidates += archive.candidates;
				stats.device_archive_selected_members += archive.selected_members;
				stats.device_archive_original_cpu_queries += archive.original_cpu_queries;
				stats.device_archive_fallbacks += archive.fallback ? 1 : 0;
				stats.device_archive_batches.push_back(std::move(archive));
			}
		}
		else
		{
			objects.emplace_back();
			loaded = target_model::is_darwin(invocation.target)
				? native::object::read_macho_object(path, objects.back(), error)
				: native::object::read_elf_object(path, objects.back(), error);
		}
		if (!loaded)
		{
#if CPPGM_TELEMETRY_ENABLED
			print_archives();
#endif
			std::cerr << "ERROR: " << error << std::endl;
			return EXIT_FAILURE;
		}
	}
	std::string error;
    const bool native_proof=invocation.target==native::Target::Linux && relocation_device==native::link::RelocationDevice::cpu;
    // A metadata row is correlation only. Re-decode and independently
    // bind the actual selected archive append interval before linking.
    for(uint32_t i=0;i<objects.size();++i) {
        auto row=native::read_native_runtime_allocation_record(objects[i]);
        if(row.status==native::NativeRuntimeRecordStatus::absent)continue;
        if(row.status!=native::NativeRuntimeRecordStatus::physical_candidate ||
           stats.obligation.requested||i!=0||!native_proof||
           invocation.link_facts_output.empty()||!invocation.sdk_cstdlib||
           invocation.no_startfiles||invocation.no_standard_libraries||
           obligation_cstdlib_begin==UINT32_MAX||obligation_cstdlib_end==UINT32_MAX)
            throw InvocationError("native provisional runtime obligation input closure refused");
        auto& closure=stats.obligation;
        closure.requested=true;closure.record=std::move(row.record);
        closure.caller_path=objects[i].path;
        closure.input.caller=i;closure.input.machine=row.machine;
        closure.input.selected_begin=obligation_cstdlib_begin;
        closure.input.selected_end=obligation_cstdlib_end;
        closure.input.selected_archive=stats.sdk_cstdlib_archive;
        closure.input.runtime_begin=obligation_stdio_begin;
        closure.input.runtime_end=obligation_stdio_end;
        closure.input.runtime_archive=stats.sdk_stdio_archive;
        closure.provider=native::link::bind_native_allocation_provider(objects,closure.input);
        if(!closure.provider.covered())throw InvocationError(closure.provider.unsupported);
    }
    if(stats.obligation.requested&&(!obligation_only_objects||obligation_user_inputs!=1))
        throw InvocationError("runtime obligation requires exactly one original explicit input object");
    NativeLinkTransactionFile image,facts_stage;
    if(native_proof && (!image.prepare(output,error) ||
        (!invocation.link_facts_output.empty() && !facts_stage.prepare(invocation.link_facts_output,error)))) {
        std::cerr << "ERROR: " << error << std::endl;return EXIT_FAILURE;
    }
    if(!invocation.native_sdk.root.empty() && stats.sdk_root.empty())
        throw InvocationError("Native SDK runtime archive was not consumed by link");
	const bool linked = native::link_executable(objects, native_proof?image.stage():output, error, &stats, invocation.target,
		!invocation.no_startfiles, !invocation.no_standard_libraries, relocation_device,
        invocation.shared_inputs.libraries.empty()?nullptr:&invocation.shared_inputs);
#if CPPGM_TELEMETRY_ENABLED
	print_archives();
	if (invocation.stats && relocation_device != native::link::RelocationDevice::cpu)
	{
		const auto& symbols = stats.device_symbol_batch;
		std::cerr << "cppgm symbol dispatch: scope=initial-objects"
			<< " architecture=" << symbols.architecture
			<< " requested=" << (symbols.requested == native::link::RelocationDevice::gpu ? "gpu" : "auto")
			<< " device=" << (!symbols.completed || (symbols.eligible && !symbols.attempted) ? "none" : symbols.used == native::link::RelocationDevice::gpu ? "gpu" : "cpu")
			<< " objects=" << symbols.objects << " candidates=" << symbols.candidates << " names=" << symbols.names
			<< " eligible=" << symbols.eligible << " attempted=" << symbols.attempted << " completed=" << symbols.completed
			<< " fallback=" << symbols.fallback << " cpu_names=" << stats.device_symbol_cpu
			<< " gpu_names=" << stats.device_symbol_gpu << " reason=" << symbols.reason << std::endl;
		std::cerr << "cppgm relocation dispatch: completed=" << linked
			<< " numeric_cpu=" << stats.device_relocation_cpu << " numeric_gpu=" << stats.device_relocation_gpu
			<< " pc64_cpu=" << stats.device_relocation_pc64_cpu << " pc64_gpu=" << stats.device_relocation_pc64_gpu
			<< " fallback_sections=" << stats.device_relocation_fallback_sections << std::endl;
		for (const auto& batch : stats.device_batches)
			std::cerr << "cppgm relocation device: object=" << batch.object << " section=" << batch.section
				<< " architecture=" << batch.architecture
				<< " requested=" << (batch.requested == native::link::RelocationDevice::gpu ? "gpu" : "auto")
				<< " device=" << (!batch.completed ? "none" : batch.used == native::link::RelocationDevice::gpu ? "gpu" : "cpu")
				<< " eligible=" << batch.eligible << " attempted=" << batch.attempted << " completed=" << batch.completed
				<< " fallback=" << batch.fallback << " relocations=" << batch.relocations << " pc64=" << batch.pc_relative64
				<< " reason=" << batch.reason << std::endl;
	}
#endif
	if (!linked)
	{
		// No stale executable is left behind (as the host linker removes it).
		if(!native_proof) {
#if __STDC_HOSTED__
            std::remove(output.c_str());
#else
            (void)cx::native::remove_capture_file(output.c_str(),output.size()+1);
#endif
        }
		std::cerr << "ERROR: " << error << std::endl;
		return EXIT_FAILURE;
	}
    if (!invocation.link_facts_output.empty())
    {
        std::ofstream facts(native_proof?facts_stage.stage():invocation.link_facts_output, std::ios::binary);
        const bool written=facts && native::link::emit_link_facts(facts, relocation_device, stats);
        facts.close();
        if (!written || !facts)
        {
            std::cerr << "ERROR: cannot write " << invocation.link_facts_output << std::endl;
            return EXIT_FAILURE;
        }
    }
    if(native_proof) {
        if(!stats.validated_inputs || !stats.validated_image ||
           !image.publish(error) || (!invocation.link_facts_output.empty() && !facts_stage.publish(error))) {
            std::cerr << "ERROR: " << (error.empty()?"native link proof incomplete":error) << std::endl;
            return EXIT_FAILURE;
        }
        image.commit();facts_stage.commit();
    }
#if CPPGM_TELEMETRY_ENABLED
	if (invocation.stats)
		std::cerr << "cppgm link stats: objects=" << stats.objects << " sections=" << stats.sections
				  << " discarded_groups=" << stats.discarded_groups << " symbols=" << stats.symbols
				  << " relocations=" << stats.relocations << " got_slots=" << stats.got_slots
				  << " device_relocation_cpu=" << stats.device_relocation_cpu
				  << " device_relocation_gpu=" << stats.device_relocation_gpu
				  << " device_relocation_fallback_sections=" << stats.device_relocation_fallback_sections
				  << " device_relocation_pc64_cpu=" << stats.device_relocation_pc64_cpu
				  << " device_relocation_pc64_gpu=" << stats.device_relocation_pc64_gpu
				  << " device_symbol_cpu=" << stats.device_symbol_cpu << " device_symbol_gpu=" << stats.device_symbol_gpu
				  << " device_symbol_candidates=" << stats.device_symbol_candidates
				  << " device_symbol_fallbacks=" << stats.device_symbol_fallbacks
				  << " device_archive_cpu_queries=" << stats.device_archive_cpu_queries
				  << " device_archive_gpu_queries=" << stats.device_archive_gpu_queries
				  << " device_archive_candidates=" << stats.device_archive_candidates
				  << " device_archive_selected_members=" << stats.device_archive_selected_members
				  << " device_archive_original_cpu_queries=" << stats.device_archive_original_cpu_queries
				  << " device_archive_fallbacks=" << stats.device_archive_fallbacks
                  << " archive_inputs=" << stats.archive_inputs
                  << " archive_member_decodes=" << stats.archive_member_decodes
                  << " archive_selected_members=" << stats.device_archive_selected_members
                  << " archive_prior_object_visits=" << stats.archive_prior_object_visits
                  << " archive_prior_symbol_visits=" << stats.archive_prior_symbol_visits
                  << " archive_selected_symbol_visits=" << stats.archive_selected_symbol_visits
                  << " archive_wanted_visits=" << stats.archive_wanted_visits
                  << " archive_index_lookups=" << stats.archive_index_lookups
                  << " archive_index_hits=" << stats.archive_index_hits
                  << " archive_synthetic_main_moves=" << stats.archive_synthetic_main_moves
                  << " input_sections_checked=" << stats.input_sections_checked
                  << " input_symbols_checked=" << stats.input_symbols_checked
                  << " input_relocations_checked=" << stats.input_relocations_checked
                  << " executable_bytes=" << stats.executable_bytes
                  << " runtime_member_requests=" << stats.runtime.member_requests
                  << " runtime_member_hits=" << stats.runtime.member_hits
                  << " runtime_members_built=" << stats.runtime.members_built
                  << " runtime_core_objects=" << stats.runtime.core_objects
                  << " runtime_support_objects=" << stats.runtime.support_objects
                  << " runtime_eh_members=" << stats.runtime.eh_members
                  << " runtime_rtti_members=" << stats.runtime.rtti_members
                  << " runtime_tls_file_bytes=" << stats.runtime_tls_file_bytes
                  << " runtime_tls_memory_bytes=" << stats.runtime_tls_memory_bytes
                  << " runtime_tls_block_bytes=" << stats.runtime_tls_block_bytes
                  << " runtime_tls_relocations=" << stats.runtime_tls_relocations
                  << " runtime_tls_startup=" << (stats.runtime.tls_startup?1:0)
				  << " runtime_names=" << stats.runtime_members << " text_bytes=" << stats.text_bytes
				  << " rodata_bytes=" << stats.rodata_bytes << " data_bytes=" << stats.data_bytes
				  << " bss_bytes=" << stats.bss_bytes << " runtime_ms=" << stats.runtime_ms
				  << " link_ms=" << stats.link_ms << " peak_rss_kb=" << cxc::support::peak_rss_kib() << std::endl;
#endif
	return EXIT_SUCCESS;
}

bool wasm_assembly(const Input& input, const Invocation& invocation, wasm::LinkInputs& inputs, std::string& error)
{
	PreprocessorOptions options = invocation.preprocessor;
	options.assembler = true;
	options.language = SourceLanguage::C;
	options.cxx_edition = 0;
	options.builtin_declarations.clear();
	try
	{
		Preprocessor preprocessor(options, input.name);
		uint32_t location = 0;
		try
		{
			wasm::Object object;
			wasm::assemble(preprocessor, object, invocation.target, location);
			inputs.objects.push_back(std::move(object));
			return true;
		}
		catch (const wasm::WasmError& failure)
		{
			error = preprocessor.describe(location, failure.what());
		}
		catch (const PreprocessError& failure)
		{
			error = preprocessor.describe(failure);
		}
		catch (const SourceError& failure)
		{
			error = preprocessor.describe(failure);
		}
	}
	catch (const PreprocessError& failure)
	{
		error = input.name + ": " + failure.what();
	}
	catch (const SourceError& failure)
	{
		error = input.name + ": " + failure.what();
	}
	return false;
}

void configure_wasm_lowering(lower::ProgramLowering& lowering, const Invocation& invocation)
{
	// An object's LowIR before optimization is the same at every level.
	lowering.set_c_constant_demand(!invocation.debug_info);
	lowering.set_optimizing(true);
	lowering.set_strict_aliasing(invocation.strict_aliasing);
	lowering.set_symbol_visibility(invocation.visibility, invocation.visibility_inlines_hidden);
}

bool lower_wasm_source(
	const Input& input, const Invocation& invocation, lower::ProgramLowering& lowering, bool final_source)
{
	UnitWork work;
	double front_ms = 0;
	const auto start = cxc::support::phase_now();
	if (!lower_source(input, invocation, lowering, work, front_ms, start))
		return false;
	if (final_source)
		lowering.finish();
#if CPPGM_TELEMETRY_ENABLED
	if (invocation.stats)
		std::cerr << "cppgm wasm frontend stats " << input.name << ": front_ms=" << front_ms
				  << " lower_ms=" << cxc::support::milliseconds_since(start) - front_ms << " specializations=" << work.specializations
				  << " instantiated_functions=" << work.instantiated_functions << " resolutions=" << work.resolutions
				  << " candidates=" << work.candidates << std::endl;
#endif
	return true;
}

bool add_wasm_object(
	lowir::Program& program, const backend::Options& options, wasm::LinkInputs& inputs, std::string& error)
{
	std::string dump = program.target == target_model::Target::Wasm64 ? "machine_ir wasm64 1\n"
																	  : "machine_ir wasm32 1\n";
	wasm::Object object;
	if (!wasm::compile_object(program, options, object, dump, error))
		return false;
	inputs.objects.push_back(std::move(object));
	return true;
}

// One translation unit's posttoken records (`sof`, the PA2 tokens, `eof`);
// false after an error.
// With `lowir_output`, -S -emit-lowir: the program is written there as text
// instead of compiled.
bool wasm_input(const Input& input, const Invocation& invocation, const backend::Options& options,
	wasm::LinkInputs& inputs, std::string& error, const std::string* lowir_output)
{
	if (input.kind == Input::Kind::Assembly)
		return wasm_assembly(input, invocation, inputs, error);
	if (input.kind == Input::Kind::Object || input.kind == Input::Kind::Library)
	{
		if (invocation.compile_only)
			throw InvocationError("-c requires a source or LowIR input");
		try
		{
			wasm::read_link_inputs(
				input.kind == Input::Kind::Library ? find_library(invocation, input.name) : input.name, inputs);
			return true;
		}
		catch (const wasm::WasmError& failure)
		{
			error = failure.what();
			return false;
		}
	}
	lowir::Program program;
	if (input.kind == Input::Kind::LowIR)
	{
		if (!lowir::read_program_files(program, { input.name }, error))
			return false;
	}
	else
	{
		program.target = invocation.target;
		program.explicit_target = true;
		lower::ProgramLowering lowering(program);
		configure_wasm_lowering(lowering, invocation);
		if (!lower_wasm_source(input, invocation, lowering, true))
			return false;
	}
	if (lowir_output != nullptr)
	{
		wasm::optimize_object_program(program, options, nullptr);
		if (lowir::write_program_file(program, *lowir_output))
			return true;
		error = "cannot write " + *lowir_output;
		return false;
	}
	return add_wasm_object(program, options, inputs, error);
}

bool compile_wasm_sources(SourceInputs sources, const Invocation& invocation, const backend::Options& options,
	wasm::LinkInputs& inputs, std::string& error)
{
	lowir::Program program;
	program.target = invocation.target;
	program.explicit_target = true;
	lower::ProgramLowering lowering(program);
	configure_wasm_lowering(lowering, invocation);
	lowering.merge_inline_variables();
	for (const Input* input = sources.begin; input != sources.end; ++input)
		if (!lower_wasm_source(*input, invocation, lowering, input + 1 == sources.end))
			return false;
	return add_wasm_object(program, options, inputs, error);
}

int wasm_mode(const Invocation& invocation)
{
	if (invocation.compile_only && invocation.inputs.size() != 1 && !invocation.output.empty())
		throw InvocationError("cannot specify -o with -c and several inputs");
	backend::Options options;
	options.target = invocation.target;
	options.output = invocation.output.empty() ? "a.wasm" : invocation.output;
	options.optimization_level = invocation.optimizer.level;
	options.stats = invocation.stats;
	options.exports = invocation.exports;
	options.sysroot = invocation.sysroot;
	options.resource_directory = invocation.resource_directory;
	options.cxx_runtime = true;
	options.exceptions = invocation.preprocessor.modes.exceptions;
	options.no_standard_libraries = invocation.no_standard_libraries;
	options.no_startfiles = invocation.no_startfiles;
	options.wasm_atomics = invocation.preprocessor.atomics_enabled;
	options.assembly_text = invocation.x86_code.assembly_text;
	options.wasm_link = invocation.wasm_link;
	options.wasm_link.fold_functions |= invocation.whole_source_lto;
	options.wasm_link.compact_relocations = invocation.optimizer.minimize_size;
	if (invocation.wasm_stack_size != 0)
		options.wasm_stack_size = invocation.wasm_stack_size;
	options.optimizer = &invocation.optimizer;
	options.lowir_passes = invocation.lowir_passes;
	std::string error;
	wasm::LinkInputs objects;
	const SourceInputs sources = source_lto_inputs(invocation);
	const Input* end = invocation.inputs.data() + invocation.inputs.size();
	for (const Input* next = invocation.inputs.data(); next != end;)
	{
		if (next == sources.begin)
		{
			if (!compile_wasm_sources(sources, invocation, options, objects, error))
			{
				if (!error.empty())
					std::cerr << "ERROR: " << error << std::endl;
				return EXIT_FAILURE;
			}
			next = sources.end;
			continue;
		}
		const Input& input = *next++;
		const std::string lowir_output = invocation.emit_lowir ? default_output_name(invocation, input) : "";
		if (invocation.emit_lowir)
			check_output(invocation, lowir_output);
		if (!wasm_input(input, invocation, options, objects, error, invocation.emit_lowir ? &lowir_output : nullptr))
		{
			std::cerr << "ERROR: " << error << std::endl;
			return EXIT_FAILURE;
		}
		if (invocation.compile_only && !invocation.emit_lowir)
		{
			options.output = default_output_name(invocation, input);
			check_output(invocation, options.output);
			if (!wasm::output_objects(objects, options, true, error))
			{
				std::cerr << "ERROR: " << error << std::endl;
				return EXIT_FAILURE;
			}
			objects.objects.clear();
		}
	}
	if (!invocation.compile_only)
	{
		check_output(invocation, options.output);
		if (!wasm::output_objects(objects, options, false, error))
		{
			std::cerr << "ERROR: " << error << std::endl;
			return EXIT_FAILURE;
		}
	}
	return EXIT_SUCCESS;
}

bool preprocess_tokens(
	Preprocessor& preprocessor, const std::string& path, const PreprocessorOptions& options, PostTokenWriter& output)
{
	// The stream types literals as the course's preprocessor does.
	PostTokenizer tokens(preprocessor, nullptr, NumberStreamDialect(options.literals), options.target, options.gnu_c(),
		options.cxx_edition);
	tokens.set_short_wchar(options.short_wchar);
	tokens.set_c23(options.language == SourceLanguage::C && options.c_edition >= CEdition::C23);
	tokens.set_source_positions(preprocessor, options.iso_c_before_c99());
	for (;;)
	{
		const PostToken& token = tokens.next();
		if (token.kind == PostTokenKind::Invalid)
		{
			std::cerr << "ERROR: " << path << ": invalid phase-7 token" << std::endl;
			return false;
		}
		output.write(token);
		if (token.kind == PostTokenKind::EndOfFile)
			return true;
	}
}

void preprocess_source(Preprocessor& preprocessor, std::ostream& output)
{
	bool after_token = false;
	for (;;)
	{
		const PPToken& token = preprocessor.next();
		if (token.kind == PPTokenKind::EndOfFile)
			break;
		if (token.kind == PPTokenKind::WhitespaceSequence || token.kind == PPTokenKind::NewLine)
			continue;
		if (after_token)
			output.put((token.flags & kStartOfLine) != 0 ? '\n' : ' ');
		output.write(token.spelling, token.length);
		after_token = true;
	}
	if (after_token)
		output.put('\n');
}

bool preprocess_unit(const Input& source, const Invocation& invocation, std::ostream& out, PostTokenWriter& output)
{
	const std::string& input = source.name;
	const std::string path = input == "-" ? "<stdin>" : input;
	const MakeDependencies& dependencies = invocation.dependencies;
	const bool only_dependencies = dependencies.mode == MakeDependencies::Mode::Only;
	if (!only_dependencies && !invocation.dump_macros && !invocation.preprocess_text)
		output.write_line("sof " + path);
	try
	{
		const bool assembly = source.kind == Input::Kind::Assembly;
		const PreprocessorOptions& options = invocation.source_preprocessor(source);
		PreprocessorOptions assembly_options;
		if (assembly)
			assembly_options = assembly_preprocessor_options(options);
		Preprocessor preprocessor(assembly ? assembly_options : options, path, input == "-" ? &std::cin : nullptr);
		try
		{
			if (only_dependencies || invocation.dump_macros)
			{
				while (preprocessor.next().kind != PPTokenKind::EndOfFile)
				{
				}
				if (only_dependencies)
					write_make_rule(out, dependencies, output_name(input, ".o"), input == "-" ? std::string() : input,
						preprocessor.dependency_headers(dependencies.include_system));
				else
					preprocessor.dump_macros(out);
			}
			else if (assembly)
				out << assembly_source(preprocessor, invocation.target) << '\n';
			else if (invocation.preprocess_text)
				preprocess_source(preprocessor, out);
			else if (!preprocess_tokens(preprocessor, path, options, output))
				return false;
			if (invocation.trace_includes)
				preprocessor.trace_includes(std::cerr);
			if (dependencies.mode == MakeDependencies::Mode::SideFile)
				write_side_dependencies(
					invocation, input, preprocessor.dependency_headers(dependencies.include_system));
			return true;
		}
		catch (const PreprocessError& e)
		{
			std::cerr << "ERROR: " << preprocessor.describe(e) << std::endl;
		}
		catch (const SourceError& e)
		{
			std::cerr << "ERROR: " << preprocessor.describe(e) << std::endl;
		}
	}
	catch (const PreprocessError& e)
	{
		std::cerr << "ERROR: " << path << ": " << e.what() << std::endl;
	}
	return false;
}

// -E: the PA4 preproc stream of every source. -M/-MM: make rules in
// dependency order. Each mode can direct its output to a file.
int preprocess_mode(const Invocation& invocation)
{
	const MakeDependencies& dependencies = invocation.dependencies;
	const bool only_dependencies = dependencies.mode == MakeDependencies::Mode::Only;
	const std::string& path = only_dependencies && !dependencies.file.empty() ? dependencies.file : invocation.output;
	std::vector<const Input*> sources;
	for (const Input& input : invocation.inputs)
	{
		if (input.kind == Input::Kind::Source || input.kind == Input::Kind::Assembly)
			sources.push_back(&input);
		else if (only_dependencies || input.kind != Input::Kind::Library)
			throw InvocationError("preprocessing requires source inputs: " + input.name);
	}
	std::string rule_text;
	if (!invocation.module_format.empty()) {
		if (sources.size()!=1 || sources[0]->kind!=Input::Kind::Source || sources[0]->name=="-")
			throw InvocationError("P1689 requires one named C++ source");
		const auto& src=*sources[0];
		const auto same = [&](const std::string& other) {
			return !other.empty() && other!="-" &&
				cxc::gpu_compile::same_compile_facts_path(invocation.module_file, other);
		};
		if (same(src.name) || same(path) || same(invocation.module_target) ||
			(dependencies.mode==MakeDependencies::Mode::SideFile && same(side_dependencies_path(invocation,src.name))))
			throw InvocationError("P1689 dependency output aliases another input or output");
		syntax::SyntaxUnit unit(invocation.source_preprocessor(src),src.name);
		syntax::ModuleIntentDocument doc;
		if (!unit.inspect_module_source(doc,true))
			throw InvocationError(unit.error());
		for (const auto& header:unit.dependency_headers(true))
			if (same(header)) throw InvocationError("P1689 dependency output aliases an included file");
		std::ostringstream buffer;
		const bool ordinary_scan = invocation.module_format=="cxc-p1689r5";
		if (ordinary_scan) {
			if (doc.has_private_fragment || (doc.has_global_fragment && doc.introducer.name.empty()) ||
			    (!doc.introducer.name.empty() && (doc.introducer.kind!="module-interface" ||
			        !doc.introducer.exported || !doc.introducer.attributes.empty())))
				throw InvocationError("ordinary scan requires a primary interface or importing source");
			for (const auto& dependency:doc.imports)
				if (dependency.kind!="module-import" || !dependency.attributes.empty())
					throw InvocationError("ordinary scan requires direct named module imports");
		}
		write_named_module_rule(buffer,doc,invocation.module_target,ordinary_scan);
		rule_text=buffer.str();
	}
	if (!only_dependencies && sources.size() != 1 && !path.empty())
		throw InvocationError("cannot specify -o with -E and several inputs");
    bool opened=false;
    const auto emit=[&](cxc::support::DumpOutput& sink) {
        opened=true;
        return write_dump_stream(sink, [&](std::ostream& out) {
            PostTokenWriter output(sink);
            if (!only_dependencies && !invocation.dump_macros && !invocation.preprocess_text &&
                !output.write_line("preproc " + std::to_string(sources.size()))) return false;
            for (const Input* source : sources)
                if (!preprocess_unit(*source, invocation, out, output)) return false;
            if (!output.flush()) return false;
            out.flush();
            return bool(out);
        });
    };
    if (!path.empty() && path != "-") {
        check_output(invocation, path);
        if (!write_dump_file(path, DumpFileMode::replace, emit)) {
            if (!opened) throw InputOutputError("cannot write " + path);
            return EXIT_FAILURE;
        }
    } else if (!emit(cxc::support::byte_output::stdout_sink())) return EXIT_FAILURE;
    if (!rule_text.empty()) {
        std::ofstream ddi(invocation.module_file,std::ios::binary);
        if (!ddi || !(ddi << rule_text).flush()) throw InputOutputError("cannot write "+invocation.module_file);
    }
    return EXIT_SUCCESS;
}

} // namespace

int run_toolchain(const std::vector<std::string>& args, const PreprocessorOptions& base)
{

    Invocation invocation = parse(args, base);
    check_parser_pair_options(invocation);
    check_ordinary_recheck(invocation);
    if(invocation.analysis_completion&&(!invocation.syntax_only||invocation.preprocessor.cxx_edition!=29||
       (invocation.header_batch.empty()&&invocation.analysis_facts_output.empty())||
       !invocation.include_trace_output.empty()||invocation.header_stats||invocation.stats||
       invocation.dependencies.mode!=MakeDependencies::Mode::None||invocation.native_sdk.root.empty()||
       invocation.c_environment!=CEnvironment::Freestanding||invocation.function_census||
       !invocation.module_import_facts.empty()||!invocation.module_bmi.empty()||!invocation.module_facts.empty()))
        throw InvocationError("analysis completion needs an installed ordinary C++29 SDK, -fsyntax-only and only analysis outputs");
    if(!invocation.module_query_facts.empty()&&(!invocation.ordinary_module||!invocation.header_batch.empty()))
        throw InvocationError("--module-query-facts requires a single --module-ordinary action");
    if(!invocation.header_batch.empty())return run_native_header_batch(invocation);
    if(invocation.header_stats||!invocation.include_trace_output.empty()||!invocation.analysis_facts_output.empty())
        validate_native_observation(invocation);
    if (!invocation.shared_inputs.libraries.empty() || !invocation.shared_inputs.runtime_path.empty()) {
        if (invocation.shared_inputs.libraries.empty() || invocation.target!=native::Target::Linux ||
            !invocation.sdk_cstdlib || invocation.native_sdk.root.empty() || !invocation.host_link.internal ||
            invocation.no_startfiles || invocation.no_standard_libraries || invocation.native_strict ||
            invocation.strict_program || invocation.compile_only || invocation.syntax_only || invocation.preprocess_only ||
            invocation.dependencies.mode==MakeDependencies::Mode::Only || invocation.link_facts_output.empty() ||
            invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu)
            throw InvocationError("shared ABI needs an ordinary Linux x86-64 CPU cxclinker executable link with freestanding-runtime, shared inputs and link facts");
        const auto output=invocation.output.empty()?std::string("a.out"):invocation.output;
        for (const auto& path:invocation.shared_inputs.libraries) {
            if (cxc::gpu_compile::same_compile_facts_path(path,output) ||
                cxc::gpu_compile::same_compile_facts_path(path,invocation.link_facts_output))
                throw InvocationError("shared input aliases a link output");
        }
    }
    if(!invocation.program_facts_output.empty()) {
        if(!invocation.whole_source_lto||!invocation.compile_only||invocation.inputs.size()!=2||
            invocation.output.empty()||invocation.output=="-"||invocation.native_strict||invocation.strict_program||
            invocation.syntax_only||invocation.preprocess_only||invocation.emit_lowir||invocation.x86_code.assembly_text||
            invocation.optimizer.level!=0||invocation.target!=native::Target::Linux||
            invocation.c_environment!=CEnvironment::Freestanding||!invocation.host_link.internal||
            invocation.native_sdk.root.empty()||!invocation.native_sdk.freestanding_headers_selected||
            invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
            invocation.dependencies.mode!=MakeDependencies::Mode::None||
            !invocation.compile_facts_output.empty()||!invocation.link_facts_output.empty()||
            !invocation.typed_facts_output.empty()||!invocation.diagnostic_facts_output.empty()||
            !invocation.dependency_facts_output.empty()||!invocation.safety_report_output.empty()||
            !invocation.ownership_facts.empty()||!invocation.cpp2_facts_output.empty()||
            !invocation.strict_module_manifest.empty()||!invocation.module_provider.empty()||
            !invocation.module_bmi.empty()||!invocation.module_facts.empty()||!invocation.module_imports.empty()||
            !invocation.module_import_facts.empty()||!invocation.module_batch.empty()||!invocation.module_batch_facts.empty()||
            !invocation.module_file.empty()||!invocation.module_format.empty()||!invocation.module_target.empty())
            throw InvocationError("--emit-program-facts requires ordinary selected Linux x64 CPU C++ -O0 full-LTO -c, exactly two explicit sources and distinct outputs");
        const auto same=cxc::gpu_compile::same_compile_facts_path;
        for(const auto& input:invocation.inputs) {
            const auto& options=invocation.source_preprocessor(input);
            if(input.kind!=Input::Kind::Source||input.name=="-"||ends_with(input.name,".cpp2")||
                options.language!=SourceLanguage::Cxx||!options.cxx_freestanding)
                throw InvocationError("--emit-program-facts requires two explicit freestanding C++ sources");
            if(same(input.name,invocation.output)||same(input.name,invocation.program_facts_output))
                throw InvocationError("program facts output aliases a source input");
        }
        if(same(invocation.inputs[0].name,invocation.inputs[1].name)||
            same(invocation.output,invocation.program_facts_output))
            throw InvocationError("program facts sources and outputs must be distinct");
        check_output(invocation,invocation.output);
        check_output(invocation,invocation.program_facts_output);
    }
    if(invocation.ordinary_module && (invocation.native_strict || invocation.strict_program ||
       !invocation.strict_module_manifest.empty() || !invocation.module_batch.empty() ||
       !invocation.module_batch_facts.empty() || !invocation.ownership_facts.empty() ||
       !invocation.safety_report_output.empty() || !invocation.program_facts_output.empty() ||
       !invocation.module_file.empty() || !invocation.module_format.empty() || !invocation.module_target.empty() ||
       !invocation.typed_facts_output.empty() || !invocation.cpp2_facts_output.empty()))
        throw InvocationError("--module-ordinary is incompatible with Strict, batches and alternate provider modes");
    NativeStrictModuleProgram module_program;
    if(!invocation.strict_module_manifest.empty()) {
        if(!invocation.native_strict||!invocation.compile_only||!invocation.inputs.empty()||
           !invocation.module_batch.empty()||!invocation.module_batch_facts.empty()||
           !invocation.module_provider.empty()||!invocation.module_bmi.empty()||!invocation.module_facts.empty()||
           !invocation.module_imports.empty()||!invocation.module_import_facts.empty()||
           invocation.native_sdk.root.empty()||invocation.preprocessor.cxx_edition<20||invocation.preprocessor.language!=SourceLanguage::Cxx)
            throw InvocationError("Strict module program requires an explicit same-invocation C++20+ group, no external BMI or positional source");
        std::string error;
        if(!read_strict_module_program(invocation.strict_module_manifest,
              {invocation.output,invocation.safety_report_output,invocation.ownership_facts},module_program,error))
            throw InvocationError(error);
        for(const auto& u:module_program.units)invocation.inputs.push_back(Input{Input::Kind::Source,u.source,false,false});
        invocation.module_program=&module_program;
    }
    const bool provider=!invocation.module_provider.empty()||!invocation.module_bmi.empty()||!invocation.module_facts.empty();
    const bool importer=!invocation.module_imports.empty()||!invocation.module_import_facts.empty();
    const bool cpp2=std::any_of(invocation.inputs.begin(),invocation.inputs.end(),
        [](const Input& in){return ends_with(in.name,".cpp2");});
    if(cpp2||!invocation.cpp2_facts_output.empty()) {
        if(!cpp2||invocation.inputs.size()!=1||invocation.inputs.front().kind!=Input::Kind::Source||
           !invocation.source_language.empty()||invocation.cpp2_user_preprocessing||
           invocation.output.empty()||invocation.output=="-"||!invocation.compile_only||
           invocation.syntax_only||invocation.preprocess_only||invocation.emit_lowir||invocation.x86_code.assembly_text||
           invocation.whole_source_lto||invocation.strict_program||!invocation.ownership_facts.empty()||
           (!invocation.safety_report_output.empty()&&!invocation.native_strict)||
           provider||importer||!invocation.module_batch.empty()||!invocation.module_batch_facts.empty()||
           invocation.zero_automatic_variables||invocation.ignore_narrowing||
           invocation.dependencies.mode==MakeDependencies::Mode::Only||!invocation.module_file.empty()||
           !invocation.module_format.empty()||!invocation.module_target.empty()||!invocation.link_facts_output.empty()||
           invocation.target!=native::Target::Linux||
           invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
           invocation.preprocessor.language!=SourceLanguage::Cxx||
           (invocation.standard!="c++23"&&invocation.standard!="c++26"))
            throw InvocationError("Native Cpp2 requires one .cpp2 source, Linux x86-64 CPU C++23/26 -c, distinct explicit object, no external preprocessing or modules");
        return compile_native_reports(invocation,false);
    }
    if(!invocation.module_batch.empty()||!invocation.module_batch_facts.empty()) {
        if(invocation.native_strict)throw InvocationError("native module batch cannot prove imported body safety in Strict mode");
        if(invocation.module_batch.empty()||invocation.module_batch_facts.empty()||provider||importer||
           !invocation.inputs.empty()||!invocation.output.empty()||!invocation.compile_only||invocation.syntax_only||
           invocation.preprocess_only||invocation.emit_lowir||invocation.x86_code.assembly_text||
           invocation.whole_source_lto||invocation.strict_program||!invocation.ownership_facts.empty()||
           invocation.zero_automatic_variables||invocation.ignore_narrowing||
           invocation.dependencies.mode!=MakeDependencies::Mode::None||!invocation.safety_report_output.empty()||
           !invocation.compile_facts_output.empty()||!invocation.link_facts_output.empty()||
           !invocation.typed_facts_output.empty()||!invocation.diagnostic_facts_output.empty()||!invocation.dependency_facts_output.empty()||
           !invocation.module_file.empty()||!invocation.module_format.empty()||!invocation.module_target.empty()||
           invocation.target!=native::Target::Linux||
           invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
           invocation.preprocessor.language!=SourceLanguage::Cxx||invocation.preprocessor.cxx_edition<20)
            throw InvocationError("native module batch requires ordinary C++20+ Linux x86-64 CPU -c, explicit manifest and facts only");
        return compile_module_batch(invocation);
    }
    if(invocation.ordinary_module && ((!provider&&!importer) || (provider&&!invocation.module_import_facts.empty())))
        throw InvocationError("--module-ordinary requires one provider or importer and its corresponding facts path");
    if(importer && !(provider && invocation.ordinary_module)) {
        if(invocation.native_strict)
            throw InvocationError("native module importer cannot prove imported body safety in Strict mode");
        if(provider||invocation.module_imports.empty()||invocation.module_import_facts.empty()||
           invocation.output.empty()||invocation.output=="-"||!invocation.compile_only||invocation.syntax_only||
           invocation.preprocess_only||invocation.emit_lowir||invocation.x86_code.assembly_text||
           invocation.whole_source_lto||invocation.dependencies.mode!=MakeDependencies::Mode::None||
           !invocation.compile_facts_output.empty()||!invocation.link_facts_output.empty()||
           invocation.inputs.size()!=1||invocation.inputs.front().kind!=Input::Kind::Source||
           invocation.inputs.front().name=="-"||invocation.target!=native::Target::Linux||
           invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
           invocation.source_preprocessor(invocation.inputs.front()).language!=SourceLanguage::Cxx||
           invocation.source_preprocessor(invocation.inputs.front()).cxx_edition<20)
            throw InvocationError("native module importer requires one ordinary C++20+ Linux x86-64 CPU -c source and explicit BMI mappings, object and facts outputs");
    }

    if(provider) {
        if(!native_module_name(invocation.module_provider)||invocation.module_bmi.empty()||
           invocation.module_facts.empty()||invocation.output.empty()||invocation.output=="-"||
           (!invocation.native_strict&&!invocation.ordinary_module)||!invocation.compile_only||invocation.syntax_only||
           invocation.preprocess_only||invocation.emit_lowir||invocation.x86_code.assembly_text||
           invocation.whole_source_lto||invocation.dependencies.mode!=MakeDependencies::Mode::None||
           !invocation.compile_facts_output.empty()||!invocation.link_facts_output.empty()||
           invocation.inputs.size()!=1||invocation.inputs.front().kind!=Input::Kind::Source||
           invocation.inputs.front().name=="-"||invocation.target!=native::Target::Linux||
           invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
           invocation.source_preprocessor(invocation.inputs.front()).language!=SourceLanguage::Cxx||
           invocation.source_preprocessor(invocation.inputs.front()).cxx_edition<20)
            throw InvocationError("native module provider requires one C++20+ Linux x86-64 CPU source, Strict -c and explicit module, object, BMI and facts outputs");
    }
    if(invocation.impact_only&&(invocation.native_strict||invocation.strict_program||
       !invocation.ownership_facts.empty()||!invocation.safety_report_output.empty()||
       !invocation.cpp2_facts_output.empty()||provider||importer||invocation.ordinary_module))
        throw InvocationError("impact facts require an ordinary non-module C++ compile without safety or ownership proofs");
    const bool semantic_reporting=!invocation.typed_facts_output.empty()||!invocation.diagnostic_facts_output.empty();
    const bool reporting=semantic_reporting||!invocation.dependency_facts_output.empty()||
        (!invocation.syntax_only&&(invocation.header_stats||!invocation.include_trace_output.empty()));
    if(reporting&&((provider&&!invocation.ordinary_module&&semantic_reporting)||invocation.output.empty()||invocation.output=="-"||!invocation.compile_only||
       invocation.syntax_only||invocation.preprocess_only||invocation.emit_lowir||invocation.x86_code.assembly_text||
       invocation.whole_source_lto||invocation.dependencies.mode==MakeDependencies::Mode::Only||
       invocation.inputs.size()!=1||invocation.inputs.front().kind!=Input::Kind::Source||
       invocation.inputs.front().name=="-"||invocation.target!=native::Target::Linux||
       invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
       invocation.source_preprocessor(invocation.inputs.front()).language!=SourceLanguage::Cxx))
        throw InvocationError("native facts require one Linux x86-64 CPU C++ -c source and explicit object output");
    if (!invocation.safety_report_output.empty() && !invocation.native_strict)
        throw InvocationError("Native safety report requires strict mode");
    if(!invocation.native_strict&&!invocation.strict_program&&!invocation.ownership_facts.empty()) {
        if(!ends_with(invocation.output,".obj"))
            throw InvocationError("provisional runtime obligation requires explicit .obj Course object output");
        if(!invocation.sdk_cstdlib||!invocation.compile_only||invocation.typed_facts_output.empty()||
           invocation.dependency_facts_output.empty()||invocation.inputs.size()!=1||
           invocation.inputs.front().kind!=Input::Kind::Source||invocation.optimizer.level!=0||
           provider||importer||invocation.syntax_only||invocation.preprocess_only||invocation.emit_lowir||
           invocation.x86_code.assembly_text||invocation.whole_source_lto||invocation.zero_automatic_variables||
           invocation.ignore_narrowing||!invocation.link_facts_output.empty()||invocation.native_sdk.cstdlib_archive_image.empty())
            throw InvocationError("provisional runtime obligation audit requires selected runtime, ordinary one-source -O0 -c, typed/dependency/ownership facts");
        const auto header=invocation.native_sdk.cstdlib_include_dir+"/cx/native_allocation_api.hpp";
        for(const auto& h:invocation.native_sdk.header_inputs)if(h.path==header) {
            if(!invocation.provisional_role.path.empty())throw InvocationError("duplicate selected runtime allocation role");
            invocation.provisional_role={h.path,h.text,h.device,h.inode};
        }
        if(invocation.provisional_role.path.empty())
            throw InvocationError("selected SDK lacks exact pinned runtime allocation role");
        invocation.provisional_runtime=true;
    }
    if(!invocation.provisional_runtime&&(invocation.strict_program||!invocation.ownership_facts.empty())) {
        if(!invocation.strict_program||!invocation.native_strict||!invocation.compile_only||invocation.syntax_only||
           invocation.ownership_facts.empty()||invocation.safety_report_output.empty()||invocation.output.empty()||
           invocation.inputs.size()<2||invocation.inputs.size()>32||invocation.target!=native::Target::Linux||
           invocation.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
           invocation.preprocess_only||invocation.emit_lowir||invocation.x86_code.assembly_text||invocation.whole_source_lto||
           invocation.zero_automatic_variables||invocation.ignore_narrowing||invocation.dependencies.mode!=MakeDependencies::Mode::None||
           reporting||provider||importer||!invocation.compile_facts_output.empty()||!invocation.link_facts_output.empty()||
           !invocation.module_file.empty()||!invocation.module_format.empty()||!invocation.module_target.empty())
            throw InvocationError("Native Strict program requires 2-32 ordered C++ sources, -c and distinct object, safety and ownership outputs");
        for(size_t i=0;i<invocation.inputs.size();++i) {
            const auto& input=invocation.inputs[i];
            if(input.kind!=Input::Kind::Source||input.name=="-"||invocation.source_preprocessor(input).language!=SourceLanguage::Cxx)
                throw InvocationError("Native Strict program accepts only explicit C++ sources");
            for(size_t j=0;j<i;++j)if(cxc::gpu_compile::same_compile_facts_path(input.name,invocation.inputs[j].name))
                throw InvocationError("duplicate Native Strict program source");
        }
        return compile_strict_program(invocation);
    }
    if (invocation.native_strict) {
        // A bounded, one-TU C++ source contract. Objects, LowIR text, C,
        // syntax views, linking and accelerator paths carry no proven scope
        // and must never be accepted as Strict by this entry point.
        if (invocation.inputs.size() != 1 || invocation.inputs.front().kind != Input::Kind::Source ||
            invocation.inputs.front().name == "-" ||
            invocation.source_preprocessor(invocation.inputs.front()).language != SourceLanguage::Cxx ||
            invocation.preprocessor.source_lex.compile_device != cxc::gpu_compile::Device::cpu ||
            invocation.preprocess_only || invocation.emit_lowir ||
            invocation.x86_code.assembly_text || invocation.whole_source_lto ||
            invocation.zero_automatic_variables || invocation.ignore_narrowing ||
            invocation.dependencies.mode == MakeDependencies::Mode::Only ||
            !invocation.module_file.empty() || !invocation.module_format.empty() ||
            !invocation.module_target.empty() || !invocation.link_facts_output.empty() ||
            invocation.target != native::Target::Linux ||
            (!invocation.compile_only && !invocation.syntax_only))
            throw InvocationError("Native Strict requires one Linux x86-64 CPU C++ source with -c or -fsyntax-only");
        const auto& report = invocation.safety_report_output;
        if (invocation.dependencies.mode == MakeDependencies::Mode::SideFile) {
            const auto& input=invocation.inputs.front();
            const auto dep=side_dependencies_path(invocation,input.name);
            check_output(invocation,dep);
            if (dep=="-" || cxc::gpu_compile::same_compile_facts_path(dep,input.name) ||
                (!invocation.syntax_only && cxc::gpu_compile::same_compile_facts_path(
                    dep,default_output_name(invocation,input))) ||
                (!report.empty() && cxc::gpu_compile::same_compile_facts_path(dep,report)) ||
                (!invocation.compile_facts_output.empty() && cxc::gpu_compile::same_compile_facts_path(
                    dep,invocation.compile_facts_output)))
                throw InvocationError("Native Strict dependency output must be a distinct file");
        }
        if (!report.empty()) {
            check_output(invocation,report);
            const auto& input = invocation.inputs.front();
            if (cxc::gpu_compile::same_compile_facts_path(input.name,report) ||
                (!invocation.syntax_only && cxc::gpu_compile::same_compile_facts_path(
                    default_output_name(invocation,input),report)) ||
                (!invocation.compile_facts_output.empty() &&
                 cxc::gpu_compile::same_compile_facts_path(invocation.compile_facts_output,report)))
                throw InvocationError("native safety report cannot replace the input, primary output or compile facts");
        }
    }
    if (!invocation.module_file.empty() || !invocation.module_format.empty() || !invocation.module_target.empty()) {
        if (!invocation.preprocess_only ||
            (invocation.module_format!="p1689r5" && invocation.module_format!="cxc-p1689r5") ||
            invocation.module_file.empty() || invocation.module_file=="-" || invocation.module_target.empty() ||
            invocation.dump_macros || invocation.dependencies.mode==MakeDependencies::Mode::Only)
            throw InvocationError("P1689 scan requires -E, -fdeps-format=p1689r5, -fdeps-file=PATH, -fdeps-target=OUTPUT");
    }
    if (invocation.dependencies.mode == MakeDependencies::Mode::SideFile &&
        (!invocation.compile_facts_output.empty() || !invocation.link_facts_output.empty()))
    {
        const std::string& facts = invocation.compile_facts_output.empty() ?
            invocation.link_facts_output : invocation.compile_facts_output;
        for (const Input& input : invocation.inputs)
        {
            if (input.kind != Input::Kind::Source && input.kind != Input::Kind::Assembly) continue;
            const std::string file = side_dependencies_path(invocation, input.name);
            if (file != "-" && cxc::gpu_compile::same_compile_facts_path(file, facts))
                throw InvocationError("facts path is the same as the dependency output");
        }
    }
    if (!invocation.link_facts_output.empty())
    {
        const bool native_elf = invocation.target == native::Target::Linux ||
                                invocation.target == native::Target::AArch64Linux;
        if (!native_elf || invocation.compile_only || invocation.preprocess_only || invocation.syntax_only ||
            invocation.dependencies.mode == MakeDependencies::Mode::Only || link_for_host(invocation))
            throw InvocationError("--emit-link-facts requires an internal native ELF executable link");
        const std::string output = invocation.output.empty() ? "a.out" : invocation.output;
        if (cxc::gpu_compile::same_compile_facts_path(output, invocation.link_facts_output))
            throw InvocationError("link facts path is the same as the executable output");
        check_output(invocation, invocation.link_facts_output);
    }
    if (!invocation.compile_facts_output.empty())
    {
        if (invocation.inputs.size() != 1 || invocation.preprocess_only ||
            invocation.dependencies.mode == MakeDependencies::Mode::Only ||
            invocation.whole_source_lto || target_model::is_wasm(invocation.target) ||
            (!invocation.compile_only && !invocation.syntax_only))
            throw InvocationError("--emit-compile-facts requires one native -c, -S or -fsyntax-only input");
        const Input& input = invocation.inputs.front();
        if (input.kind != Input::Kind::Source &&
            (input.kind != Input::Kind::LowIR || invocation.syntax_only))
            throw InvocationError("--emit-compile-facts requires source or a compiled LowIR input");
        check_output(invocation,invocation.compile_facts_output);
        if (cxc::gpu_compile::same_compile_facts_path(input.name,invocation.compile_facts_output))
            throw InvocationError("compile facts path is the same as the input");
        if (!invocation.syntax_only)
        {
            const auto object = default_output_name(invocation,input);
            if (cxc::gpu_compile::same_compile_facts_path(object,invocation.compile_facts_output))
                throw InvocationError("compile facts path is the same as the primary output");
        }
    }
	if (invocation.assembler_version && !invocation.preprocess_only &&
		invocation.dependencies.mode != MakeDependencies::Mode::Only)
		std::cout << "cppgm integrated assembler " CPPGM_VERSION "\n";
	if (invocation.dependencies.mode == MakeDependencies::Mode::Only)
		return preprocess_mode(invocation);
	const bool wasm_target = target_model::is_wasm(invocation.target);
	if (invocation.whole_source_lto)
	{
		if (!wasm_target && !target_model::is_aarch64(invocation.target) && invocation.target != native::Target::Linux)
			throw InvocationError("-flto=full requires an AArch64, Linux x86-64 or Wasm target");
		if (invocation.preprocess_only || invocation.syntax_only || invocation.emit_lowir ||
			(wasm_target && invocation.compile_only))
			throw InvocationError("-flto=full requires a link command or a supported native object build");
	}
	for (const Input& input : invocation.inputs)
		if (input.kind == Input::Kind::Assembly &&
			(invocation.syntax_only || invocation.emit_lowir || invocation.x86_code.assembly_text))
			throw InvocationError("assembly input requires a compile or link invocation");

	if (!wasm_target && !invocation.exports.empty())
		throw InvocationError("explicit function exports require a Wasm target");
	if (invocation.preprocess_only)
		return preprocess_mode(invocation);
	if (target_model::is_i386(invocation.target) && !invocation.syntax_only && !invocation.compile_only)
		throw InvocationError("use an ELF i386 linker for this target");
    if(invocation.header_stats)return profile_header_action(invocation);
	if (invocation.syntax_only)
	{
        if(!invocation.include_trace_output.empty()||!invocation.analysis_facts_output.empty())
            return analyze_native_observations(invocation);
		for (const Input& input : invocation.inputs)
		{
			native::object::ObjectFile object;
			if (input.kind == Input::Kind::Source &&
				!compile_native_sources({ &input, &input + 1 }, invocation, native::EhModel::Host, object))
				return EXIT_FAILURE;
		}
		return EXIT_SUCCESS;
	}
	if (wasm_target)
		return wasm_mode(invocation);
    if(!invocation.recheck_private.empty())return compile_ordinary_recheck(invocation);
    if(invocation.ordinary_module)return compile_native_reports(invocation,false);
    if(provider)return compile_module_provider(invocation);
    if(!invocation.strict_provider.empty())return compile_parser_pair(invocation,parse(args,base));
    if(reporting)return compile_native_reports(invocation,importer);
    if(importer)return compile_module_importer(invocation);
	if (link_for_host(invocation))
		return host_link_mode(invocation);
	return invocation.compile_only ? compile_mode(invocation) : link_mode(invocation);
}

int run_query(const std::string& flag)
{
	std::cout << host_query(flag);
	std::cout.flush();
	return std::cout ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace driver
