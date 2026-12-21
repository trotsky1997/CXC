// CXC's two compilation paths share one option planner. The native path
// enters the cppgm compiler in-process, including all --emit-* requests.
#include "cxc_platform.h"
#include <algorithm>
#include <memory>
#ifdef CXC_LINK_GNU
extern "C" int cxc_gnu_main(int argc, char** argv);
#endif

#ifndef CXC_CROSS_MINGW
int cxc_native_main(int argc, char** argv);
#endif

namespace cxc {
namespace {
const char* const kStandalone[] = { "cxlibc", "cxlibcpp", "cxcabi", "cxcrt", "cxcunwind" };
const char kVersion[] = "0.1.0";
const char kUpstream[] = "4ce048f93c9e00461b22ef3942136948da35275e";

struct Request
{
	std::string engine = "auto";
	std::string standard;
	std::string runtime = "auto";
	std::string safety;
	bool portable = false;
	bool safety_report = false;
	std::string error;
	Strings features;
	Strings rest;
	bool native = false;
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
};

bool begins(const std::string& value, const char* prefix)
{
	return value.compare(0, std::strlen(prefix), prefix) == 0;
}

bool hosted()
{
#ifdef CXC_LINK_GNU
	return true;
#else
	return false;
#endif
}

bool takes_value(const std::string& arg)
{
	const char* options[] = { "-o", "-D", "-U", "-I", "-L", "-l", "-isystem", "-iquote", "-include", "-imacros",
		"-isysroot", "--sysroot", "-MF", "-MT", "-MQ", "-B", "-Xclang", "-Xlinker", "-Xassembler", "-Xpreprocessor",
		"-x", "--target", "-target", "-fmodule-mapper", "-idirafter", "-iprefix", "-include-pch", "-resource-dir", "-A",
		"-F", "-e", "-R", "-T", "-Tbss", "-Tdata", "-Ttext", "-u", "-z", "-aux-info", "-dumpbase", "-dumpbase-ext",
		"-dumpdir", "-imultiarch", "-imultilib", "-iwithprefix", "-iwithprefixbefore", "-specs", "-wrapper", "--assert",
		"--define-macro", "--dump", "--dumpbase", "--dumpbase-ext", "--dumpdir", "--embed-directory", "--entry",
		"--for-assembler", "--for-linker", "--force-link", "--imacros", "--include", "--include-directory",
		"--include-directory-after", "--include-prefix", "--include-with-prefix", "--include-with-prefix-after",
		"--include-with-prefix-before", "--language", "--library-directory", "--output", "--prefix",
		"--print-file-name", "--print-prog-name", "--specs", "--undefine-macro", "--write-dependencies",
		"--write-user-dependencies" };
	for (const char* flag : options)
		if (arg == flag)
			return true;
	return false;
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

void parse(Request& request, const Strings& args)
{
	std::string language;
	bool header = false, other = false;
	for (size_t i = 1; i < args.size(); ++i)
	{
		const std::string& arg = args[i];
		if (arg == "--")
		{
			request.end_options = true;
			request.rest.insert(request.rest.end(), args.begin() + i, args.end());
			break;
		}
		if (begins(arg, "--backend="))
			request.engine = arg.substr(10);
		else if (arg == "--backend" && i + 1 < args.size())
			request.engine = args[++i];
		else if (arg == "--backend")
			request.error = "missing --backend value";
		else if (arg == "--version")
			request.version = true;
		else if (arg == "--help" || arg == "-h")
			request.help = true;
		else if (arg == "--print-plan" || arg == "--print-config")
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
		else if (arg == "--strict" || arg == "--verified" || begins(arg, "-fcx-safety="))
		{
			std::string mode = arg == "--strict" ? "strict" : arg == "--verified" ? "verified" : arg.substr(12);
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
			request.native |= begins(arg, "--emit-") || arg == "-emit-lowir" || arg == "-fno-lowir-passes" ||
				arg == "--stats-functions" || begins(arg, "--target=wasm");
			request.external_facts |= begins(arg, "-fcx-diagnostic-facts=");
			request.no_defaults |= !arg.empty() && arg[0] == '@';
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
			if (begins(arg, "-x") && arg.size() > 2)
			{
				language = arg.substr(2);
				request.c_input = language == "c" || language == "c-header" || language == "assembler" ||
					language == "assembler-with-cpp";
			}
			else if (arg == "-" || (!arg.empty() && arg[0] != '-'))
			{
				++request.inputs;
				const bool automatic = language.empty() || language == "none";
				if (header_language(language) || (automatic && header_name(arg)))
					header = true;
				else
					other = true;
			}
			request.rest.push_back(arg);
			if (takes_value(arg) && i + 1 < args.size())
			{
				const std::string& value = args[++i];
				request.rest.push_back(value);
				if (arg == "-x")
				{
					language = value;
					request.c_input = value == "c" || value == "c-header" || value == "assembler" ||
						value == "assembler-with-cpp";
				}
				if (arg == "--target" && begins(value, "wasm"))
					request.native = true;
			}
		}
	}
	// A PCH is a compiler output. Link flags such as -static-libstdc++
	// can otherwise give the GNU driver a spurious linker input.
	if (header && !other)
		request.compile_only = request.skip_runtime = true;
	if (request.engine == "auto")
		request.engine = request.native || !hosted() ? "native" : "gcc";
	if (request.engine == "gnu")
		request.engine = "gcc";
	if (request.engine != "native" && request.engine != "gcc")
		request.error = "unsupported backend '" + request.engine + "'";
#ifdef CXC_CROSS_MINGW
	if (request.engine == "native")
		request.error = "this Windows cross driver only emits code through the hosted backend";
#endif
	if (request.engine == "gcc" && !hosted())
		request.error = "this CXC build has no linked GNU driver";
	if (request.native && request.engine != "native")
		request.error = "this compilation requires --backend=native";
	if (!request.features.empty() && request.engine == "native")
		request.error = "experimental features require the hosted backend";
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
		if (request.engine != "gcc" || request.c_input)
			request.error = "the strict C++ subset needs the CXC hosted C++ frontend";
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

// The linked GCC driver locates its libexec, specs and libraries relative
// to argv[0]. For an SDK nested under CX's prefix, give it the SDK path.
std::string choose(const std::string& self, const Request& request)
{
	if (request.engine == "native")
		return self;
	const size_t slash = self.find_last_of("/\\");
	const std::string dir = slash == std::string::npos ? "." : self.substr(0, slash);
#ifdef _WIN32
	const char* name = "g++.exe";
#else
	const char* name = "g++";
#endif
	const std::string nested = dir + "/../lib/cxc/gcc/bin/" + name;
	return executable(nested) ? nested : dir + "/" + name;
}

Strings command(const std::string& engine, Request& request)
{
	const bool native = request.engine == "native";
	Strings args(1, engine);
	if (request.standard.empty() && !request.c_input && !request.no_defaults)
		request.standard = request.features.empty() ? "c++23" : "c++29";
	if (!request.standard.empty())
		args.push_back("-std=" + request.standard);
	args.push_back("-D__CXC__=100");
	args.push_back(native ? "-D__CXC_NATIVE__=1" : "-D__CXC_HOSTED__=1");
#if defined(__linux__) && !defined(CXC_CROSS_MINGW)
	// In the namespace launcher this prefix is mounted on /usr. A directly
	// executed application distribution has its own relocated /usr instead.
	// Infer it from the real driver path, never from PATH or the project.
	const std::string nested = "/sdk/usr/lib/cx/lib/cxc/bin/g++";
	if (!native && engine.size() >= nested.size() &&
		engine.compare(engine.size() - nested.size(), nested.size(), nested) == 0)
	{
		const std::string root = engine.substr(0, engine.size() - nested.size()) + "/sdk";
		const bool foreign = std::any_of(request.rest.begin(), request.rest.end(), [](const std::string& arg) {
			return arg == "--sysroot" || begins(arg, "--sysroot=") || begins(arg, "-isysroot");
		});
		if (!foreign)
		{
			if (access((root + "/usr/include/stdint.h").c_str(), R_OK) ||
				access((root + "/usr/lib/Scrt1.o").c_str(), R_OK))
				request.error = "incomplete CX application sysroot";
			args.push_back("--sysroot=" + root);
		}
	}
#endif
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
#endif
		args.push_back("-Wl,--end-group");
	}
	return args;
}

// Return the length of one Unicode scalar value, rejecting overlong forms,
// surrogate code points and incomplete sequences.
size_t utf8_length(const std::string& value, size_t i)
{
	unsigned char c = value[i];
	if (c < 0x80)
		return 1;
	if (c < 0xc2 || c > 0xf4)
		return 0;
	size_t n = c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
	if (n > value.size() - i)
		return 0;
	unsigned char next = value[i + 1];
	if ((c == 0xe0 && next < 0xa0) || (c == 0xed && next >= 0xa0) || (c == 0xf0 && next < 0x90) ||
		(c == 0xf4 && next >= 0x90))
		return 0;
	for (size_t k = 1; k < n; ++k)
		if ((value[i + k] & 0xc0) != 0x80)
			return 0;
	return n;
}

bool text_bytes(const std::string& value)
{
	for (size_t i = 0; i < value.size();)
	{
		size_t n = utf8_length(value, i);
		if (!n || !value[i])
			return false;
		i += n;
	}
	return true;
}

std::string base64(const std::string& value)
{
	static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string result;
	for (size_t i = 0; i < value.size(); i += 3)
	{
		const size_t left = value.size() - i;
		unsigned bits = static_cast<unsigned char>(value[i]) << 16;
		if (left > 1)
			bits |= static_cast<unsigned char>(value[i + 1]) << 8;
		if (left > 2)
			bits |= static_cast<unsigned char>(value[i + 2]);
		result += alphabet[bits >> 18];
		result += alphabet[(bits >> 12) & 63];
		result += left > 1 ? alphabet[(bits >> 6) & 63] : '=';
		result += left > 2 ? alphabet[bits & 63] : '=';
	}
	return result;
}

// Validate the compact record grammar emitted by the pinned C++ frontend
// before embedding anything in the driver's one JSON document. A partial
// record after an interrupted compiler must not invalidate the envelope.
class FactRecords
{
	const std::string& bytes;
	size_t pos;

	bool take(char c)
	{
		while (pos < bytes.size() && (bytes[pos] == ' ' || bytes[pos] == '\t'))
			++pos;
		if (pos == bytes.size() || bytes[pos] != c)
			return false;
		++pos;
		return true;
	}

	bool token(const char* expected)
	{
		const size_t n = std::strlen(expected);
		if (bytes.compare(pos, n, expected) != 0)
			return false;
		pos += n;
		return true;
	}

	bool string_body()
	{
		while (pos < bytes.size())
		{
			unsigned char c = bytes[pos++];
			if (c == '"')
				return true;
			if (c < 32)
				return false;
			if (c != '\\')
				continue;
			if (pos == bytes.size())
				return false;
			char escape = bytes[pos++];
			if (escape == 'u')
			{
				for (int n = 0; n < 4; ++n)
					if (pos == bytes.size() || !std::strchr("0123456789abcdefABCDEF", bytes[pos++]))
						return false;
			}
			else if (!std::strchr("\"\\/bfnrt", escape))
				return false;
		}
		return false;
	}

	bool value(unsigned depth)
	{
		if (depth > 32)
			return false;
		if (take('"'))
			return string_body();
		bool object = take('{');
		if (object || take('['))
		{
			char end = object ? '}' : ']';
			if (take(end))
				return true;
			do
			{
				if (object && (!take('"') || !string_body() || !take(':')))
					return false;
				if (!value(depth + 1))
					return false;
			} while (take(','));
			return take(end);
		}
		if (token("true") || token("false") || token("null"))
			return true;
		if (pos < bytes.size() && bytes[pos] == '-')
			++pos;
		if (pos == bytes.size() || bytes[pos] < '0' || bytes[pos] > '9')
			return false;
		if (bytes[pos++] != '0')
			while (pos < bytes.size() && bytes[pos] >= '0' && bytes[pos] <= '9')
				++pos;
		return true;
	}

public:
	explicit FactRecords(const std::string& input) : bytes(input), pos(0) {}

	bool valid()
	{
		if (!text_bytes(bytes))
			return false;
		const char prefix[] = "{\"schema\": \"cxc.diagnostic-facts.v1\", \"kind\": \"diagnostic\",";
		while (pos < bytes.size())
			if (bytes.compare(pos, sizeof(prefix) - 1, prefix) || !value(0) || !take('\n'))
				return false;
		return true;
	}
};

std::string quoted(const std::string& value)
{
	static const char hex[] = "0123456789abcdef";
	std::string result = "\"";
	for (size_t i = 0; i < value.size(); ++i)
	{
		unsigned char c = value[i];
		if (c >= 0x80)
		{
			size_t n = utf8_length(value, i);
			if (n)
			{
				result.append(value, i, n);
				i += n - 1;
			}
			else
				result += "\\ufffd";
			continue;
		}
		if (c == '"' || c == '\\')
			result += '\\';
		if (c < 32)
		{
			result += "\\u00";
			result += hex[c >> 4];
			result += hex[c & 15];
		}
		else
			result += static_cast<char>(c);
	}
	return result + '"';
}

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
	const bool plain = text_bytes(data);
	std::cout << ",\"" << name << "Bytes\":" << data.size() << ",\"" << name << "Encoding\":\""
			  << (plain ? "utf-8" : "base64") << "\",\"" << name << "\":";
	if (plain)
		std::cout << quoted(data);
	else
		std::cout << '"' << base64(data) << '"';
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
		facts_status = "captured";
		if (!diagnostics.empty())
		{
			diagnostics.pop_back();
			std::replace(diagnostics.begin(), diagnostics.end(), '\n', ',');
		}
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
		std::cout << "{\"schema\":\"cxc.compile.v1\",\"ok\":" << (exit_code || !error.empty() ? "false" : "true")
				  << ",\"exitCode\":" << exit_code << ",\"backend\":" << quoted(request.engine)
				  << ",\"standard\":" << quoted(request.standard) << ",\"runtime\":" << quoted(request.runtime)
				  << ",\"diagnosticFacts\":" << (capability ? "\"cxc.diagnostic-facts.v1\"" : "null")
				  << ",\"factsStatus\":" << quoted(facts_status) << ",\"diagnostics\":[" << diagnostics << ']';
		if (!error.empty())
			std::cout << ",\"error\":" << quoted(error);
		print_stream("stdout", out);
		print_stream("stderr", err);
		std::cout << "}\n";
		return static_cast<int>(exit_code);
	}
};

void describe(const Request& request, const Strings& argv, const std::string& self)
{
	const auto reports = request.engine == "gcc" ? frontend_reports(self) : FrontendReports{};
	std::cout << "{\"schema\":\"cxc.driver.v1\",\"driver\":\"cxc\",\"version\":" << quoted(kVersion)
			  << ",\"upstream\":" << quoted(kUpstream) << ",\"backend\":" << quoted(request.engine)
			  << ",\"inProcess\":true,\"gnuDriver\":" << (hosted() ? "\"17-20261213\"" : "null")
			  << ",\"runtime\":" << quoted(request.runtime) << ",\"standard\":" << quoted(request.standard)
			  << ",\"executable\":" << quoted(self) << ",\"argv0\":" << quoted(argv.front())
			  << ",\"safety\":" << quoted(request.safety.empty() ? "legacy" : request.safety)
			  << ",\"safetyFrontend\":" << (request.engine == "native" ? "null" : "\"cxc.safety.v1\"")
			  << ",\"diagnosticFacts\":" << (reports.diagnostics ? "\"cxc.diagnostic-facts.v1\"" : "null")
			  << ",\"overloadReport\":" << (reports.overloads ? "\"cxc.overload.v1\"" : "null")
#ifdef CXC_CROSS_MINGW
			  << ",\"target\":\"x86_64-w64-mingw32\",\"cross\":true"
#endif
			  << ",\"draft\":\"C++29\",\"conformance\":\"partial\""
			  << ",\"available\":" << (request.engine == "native" || hosted() ? "true" : "false")
			  << ",\"dialects\":[\"c++11\",\"c++14\",\"c++17\",\"c++20\",\"c++23\",\"c++26\",\"c++29\"]"
			  << ",\"experimental\":"
			  << (request.engine == "native" ? "[]" : "[\"reflection\",\"contracts\",\"modules\",\"pattern-matching\"]")
			  << ",\"linker\":"
			  << (request.compile_only                ? "null"
						 : request.internal_link      ? "\"cxclinker\""
						 : request.engine == "native" ? "\"native-auto\""
													  : "\"gnu\"")
			  << ",\"runtimeLibraries\":[";
	if (request.runtime == "freestanding" && !request.compile_only)
	{
		bool first = true;
		for (const char* name : kStandalone)
		{
			std::cout << (first ? "" : ",") << quoted(name);
			first = false;
		}
	}
	std::cout << "],\"argv\":[";
	for (size_t i = 0; i < argv.size(); ++i)
		std::cout << (i == 0 ? "" : ",") << quoted(argv[i]);
	std::cout << "]}\n";
}

const char kUsage[] = "Usage: cxc [options] input... [-o output]\n"
#ifdef CXC_CROSS_MINGW
					  "  --backend=gcc                   Windows x64 cross compiler for Linux x64\n"
#else
					  "  --backend=auto|native|gcc        select the compiler engine\n"
					  "  --linker=cxclinker              native in-process link (also --internal-link)\n"
					  "  --emit-ast|--emit-types|--emit-semantics|--emit-lowir  native compiler views\n"
#endif
					  "  -std=c++23|c++26|c++29          select a dialect (default c++23, 29 is a working draft)\n"
					  "  --strict|--verified [--portable]   enforce the CXC safety subset\n"
					  "  --safety-report=FILE             write compiler safety events as JSON lines\n"
					  "  --experimental[=features]       reflection,contracts,pattern-matching. Modules are opt-in.\n"
					  "  --runtime=auto|static|shared    hosted C++ runtime (auto uses static for executables)\n"
					  "  --runtime=freestanding          cxlibc, cxlibcpp, cxcabi, cxcrt, cxcunwind\n"
					  "  --json                          compile and report one cxc.compile.v1 result\n"
					  "  -fcx-overload-report=FILE       record C++ lookup and ranking decisions for one input\n"
					  "  --print-plan [--json]           show the exact selected command without compiling\n"
					  "  --version [--json]              identify CXC and the selected compiler\n";

int run(const Strings& args)
{
	Request request;
	parse(request, args);
	const std::string self = program_path(args[0]);
	const std::string selected = choose(self, request);
	Strings cmd = command(selected, request);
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
			std::cout << "{\"schema\":\"cxc.error.v1\",\"error\":" << quoted(request.error) << "}\n";
		else
			std::cerr << "cxc: " << request.error << '\n';
		return 2;
	}
	if (request.json)
		describe(request, cmd, self);
	else if (request.plan)
	{
		for (const std::string& arg : cmd)
			std::cout << quoted(arg) << '\n';
	}
	else if (request.version)
		std::cout << "CXC " << kVersion << " (cppgm, " << request.engine << ")\n";
	else if (request.help || args.size() == 1)
		std::cout << kUsage;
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
#else
int main(int argc, char** argv)
{
	return cxc::run(cxc::Strings(argv, argv + argc));
}
#endif
