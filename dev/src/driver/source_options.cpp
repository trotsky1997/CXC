// SPDX-License-Identifier: Apache-2.0
#include "driver/toolchain.h"
#include "lex/language_mode.h"
#include "support/tool_errors.h"
#include <algorithm>

namespace driver {

// Source dialect and feature gates share the token tools' standard names.
void language_standard(const std::string& standard, PreprocessorOptions& options)
{
	static const struct
	{
		const char* spelling;
		CEdition edition;
		bool strict;
	} c_modes[] = { { "c90", CEdition::C90, true }, { "c89", CEdition::C90, true },
		{ "iso9899:1990", CEdition::C90, true }, { "iso9899:199409", CEdition::C95, true },
		{ "gnu90", CEdition::C90, false }, { "gnu89", CEdition::C90, false }, { "c99", CEdition::C99, true },
		{ "gnu99", CEdition::C99, false }, { "c11", CEdition::C11, true }, { "gnu11", CEdition::C11, false },
		{ "c17", CEdition::C17, true }, { "gnu17", CEdition::C17, false }, { "c18", CEdition::C17, true },
		{ "gnu18", CEdition::C17, false }, { "iso9899:1999", CEdition::C99, true },
		{ "iso9899:2011", CEdition::C11, true }, { "iso9899:2017", CEdition::C17, true },
		{ "iso9899:2018", CEdition::C17, true }, { "c23", CEdition::C23, true }, { "gnu23", CEdition::C23, false },
		{ "c2x", CEdition::C23, true }, { "gnu2x", CEdition::C23, false }, { "iso9899:2024", CEdition::C23, true } };
	for (const auto& mode : c_modes)
		if (standard == mode.spelling)
		{
			options.language = SourceLanguage::C;
			options.cxx_edition = 0;
			options.c_edition = mode.edition;
			options.strict = mode.strict;
			options.literals = mode.edition >= CEdition::C23 ? NumberDialect::GnuC : NumberDialect::GnuCBeforeC23;
			return;
		}
	options.language = SourceLanguage::Cxx;
	const LanguageMode mode = ReadLanguageMode(standard);
	options.cxx_edition = mode.edition;
	options.strict = mode.strict;
}

static NumberDialect hosted_number_dialect(const PreprocessorOptions& options)
{
	const bool pedantic = options.extension_warnings == ExtensionWarnings::Errors;
	if (options.cxx_edition == 11)
		return pedantic ? NumberDialect::StrictHostedCxx11 : NumberDialect::HostedCxx11;
	if (options.cxx_edition == 14 && pedantic)
		return NumberDialect::StrictHostedCxx14;
	return HostedNumberDialect(options.cxx_edition);
}

bool trivial_auto_var_init_option(const std::string& option, bool& zero)
{
	if (option == "-ftrivial-auto-var-init=zero")
		zero = true;
	else if (option == "-ftrivial-auto-var-init=uninitialized")
		zero = false;
	else
		return false;
	return true;
}

bool c_environment_option(const std::string& option, CEnvironment& environment)
{
	if (option == "-ffreestanding" || option == "-fno-hosted")
		environment = CEnvironment::Freestanding;
	else if (option == "-fhosted" || option == "-fno-freestanding")
		environment = CEnvironment::Hosted;
	else
		return false;
	return true;
}

bool ms_anonymous_structs_option(const std::string& option, bool& enabled)
{
	if (option == "-fms-anonymous-structs" || option == "-fms-extensions")
		enabled = true;
	else if (option == "-fno-ms-anonymous-structs" || option == "-fno-ms-extensions")
		enabled = false;
	else
		return false;
	return true;
}

void configure_c_environment(PreprocessorOptions& options, target_model::Target target, CEnvironment environment)
{
	if (options.language != SourceLanguage::C)
	{
		if (environment == CEnvironment::Freestanding)
			throw InvocationError("a freestanding environment is supported only for C input");
		return;
	}
	const bool bare_wasm = target_model::is_bare_wasm(target);
	if (bare_wasm && environment == CEnvironment::Hosted)
		throw InvocationError("a hosted C environment requires WASI instead of the bare Wasm target");
	options.c_freestanding = bare_wasm || environment == CEnvironment::Freestanding;
}

bool c_source_filename(const std::string& path)
{
	return path.size() >= 2 && path.compare(path.size() - 2, 2, ".c") == 0;
}

void configure_source_language(const std::string& language, const std::string& standard, SourceExceptions exceptions,
	PreprocessorOptions& options, bool inferred_c)
{
	if (language == "assembler-with-cpp")
	{
		language_standard("gnu17", options);
		options.assembler = true;
		options.modes.exceptions = exceptions != SourceExceptions::Disabled;
		return;
	}

	if (!standard.empty())
		language_standard(standard, options);
	else if (language == "c" || (language.empty() && inferred_c))
		language_standard("gnu17", options);
	if (!language.empty() && language != "c" && language != "c++")
		throw InvocationError("unsupported language: " + language);
	if (!language.empty() && (language == "c") != (options.language == SourceLanguage::C))
		throw InvocationError("language standard does not match -x " + language);
	options.modes.exceptions = exceptions == SourceExceptions::Default ? options.language == SourceLanguage::Cxx
																	   : exceptions == SourceExceptions::Enabled;
	if (options.language == SourceLanguage::Cxx)
	{
		options.literals = hosted_number_dialect(options);
		if (options.strict)
			options.literals = static_cast<NumberDialect>(
				static_cast<uint16_t>(options.literals) & ~number_syntax::QuadSuffix);
	}
}

bool diagnostic_option(
	const std::string& arg, ExtensionWarnings& warnings, bool& system_headers, bool* ignore_narrowing)
{
	if (arg == "-pedantic-errors")
		warnings = ExtensionWarnings::Errors;
	else if (arg == "-pedantic")
	{
		if (warnings != ExtensionWarnings::Errors)
			warnings = ExtensionWarnings::Pedantic;
	}
	else if (arg == "-Wsystem-headers" || arg == "-Wno-system-headers")
		system_headers = arg == "-Wsystem-headers";
	else if (ignore_narrowing != nullptr &&
		(arg == "-Wno-narrowing" || arg == "-Wnarrowing" || arg == "-Werror=narrowing"))
		*ignore_narrowing = arg == "-Wno-narrowing";
	else
		return false;
	return true;
}

bool source_lex_option(const std::string& arg, SourceLexOptions& options)
{
	if (arg.compare(0, 17, "--compile-device=") == 0)
	{
		const std::string device = arg.substr(17);
		if (device == "cpu") options.compile_device = cxc::gpu_compile::Device::cpu;
		else if (device == "gpu") options.compile_device = cxc::gpu_compile::Device::gpu;
		else if (device == "auto") options.compile_device = cxc::gpu_compile::Device::automatic;
		else throw InvocationError("--compile-device requires cpu, gpu or auto");
	}
	else if (arg == "-trigraphs" || arg == "--trigraphs" || arg == "-ftrigraphs")
		options.trigraphs = SourceOption::Enabled;
	else if (arg == "-fno-trigraphs")
		options.trigraphs = SourceOption::Disabled;
	else if (arg == "-w")
		options.suppress_warnings = true;
	else if (arg == "-Werror" || arg == "-Wno-error")
		options.warnings_as_errors = arg == "-Werror";
	else if (arg == "-Wbackslash-newline-escape" || arg == "-Wno-backslash-newline-escape")
		options.warn_spaced_splices = arg == "-Wbackslash-newline-escape";
	else if (arg == "-Werror=backslash-newline-escape")
	{
		options.warn_spaced_splices = true;
		options.splice_errors = SourceOption::Enabled;
	}
	else if (arg == "-Wno-error=backslash-newline-escape")
		options.splice_errors = SourceOption::Disabled;
	else
		return false;
	return true;
}

bool fixed_x18_option(const std::string& option, bool* fixed)
{
	if (option != "-ffixed-x18" &&
		(option.compare(0, 11, "-fsanitize=") != 0 ||
			("," + option.substr(11) + ",").find(",shadow-call-stack,") == std::string::npos))
		return false;
	if (fixed != nullptr)
		*fixed = true;
	return true;
}

bool float_contract_option(const std::string& option, FloatContract& mode)
{
	const bool fast = option == "-ffast-math" || option == "-ffp-contract=fast";
	if (!fast && option != "-fno-fast-math" && option.compare(0, 14, "-ffp-contract=") != 0 &&
		option != "-frounding-math" && option != "-ftrapping-math" && option != "-ffp-exception-behavior=strict" &&
		option != "-ffp-exception-behavior=maytrap" && option != "-ffp-model=strict" && option != "-ffp-model=precise")
		return false;
	if (fast)
		mode = FloatContract::Fast;
	else if (option == "-ffp-contract=on" || option == "-ffp-contract=fast-honor-pragmas")
		mode = FloatContract::Scoped;
	else
		mode = FloatContract::Off;
	return true;
}

bool sse_option(const std::string& option, uint8_t& level)
{
	const bool disable = option.compare(0, 5, "-mno-") == 0;
	if (!disable && option.compare(0, 2, "-m") != 0)
		return false;
	const std::string feature = option.substr(disable ? 5 : 2);
	const char* names[] = { "sse3", "ssse3", "sse4.1", "sse4.2" };
	for (uint8_t i = 0; i < 4; ++i)
		if (feature == names[i] || (feature == "sse4" && i == (disable ? 2 : 3)))
		{
			level = disable ? std::min(level, i) : std::max(level, static_cast<uint8_t>(i + 1));
			return true;
		}
	return false;
}

bool embed_directory_option(const std::string& option, std::vector<std::string>* paths)
{
	constexpr auto prefix_length = sizeof("--embed-dir=") - 1;
	if (option.compare(0, prefix_length, "--embed-dir=") != 0)
		return false;
	if (option.size() == prefix_length)
		throw InvocationError("missing directory after --embed-dir=");
	if (paths != nullptr)
		paths->push_back(option.substr(prefix_length));
	return true;
}

int debug_info_request(const std::string& arg)
{
	if (arg == "-g0" || arg == "-ggdb0")
		return 0;
	if (arg.compare(0, 5, "-gno-") == 0 || arg.compare(0, 3, "-gz") == 0 || arg == "-gcolumn-info" || arg == "-gpubnames" ||
		arg == "-gsplit-dwarf" || arg.compare(0, 14, "-gstrict-dwarf") == 0 || arg == "-grecord-gcc-switches")
		return -1;
	return 1;
}

int debug_type_request(const std::string& arg)
{
	const int level = debug_info_request(arg);
	if (level <= 0)
		return level;
	return arg == "-gline-tables-only" || arg == "-g1" || arg == "-ggdb1" ? 0 : 1;
}

} // namespace driver
