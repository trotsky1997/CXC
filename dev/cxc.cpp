// CXC's two compilation paths share one option planner. The native path
// enters the cppgm compiler in-process, including all --emit-* requests.
#include "cxc_platform.h"
#include <algorithm>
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
		"-x", "--target", "-target", "-fmodule-mapper", "-idirafter", "-iprefix", "-include-pch", "-resource-dir" };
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
			request.json = true;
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
	if (request.json && !(request.plan || request.help || request.version))
		request.error = "use --json with --print-plan, --version or --help";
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

std::string quoted(const std::string& value)
{
	static const char hex[] = "0123456789abcdef";
	std::string result = "\"";
	for (unsigned char c : value)
	{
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
bool diagnostic_facts(const std::string& self)
{
	if (!hosted())
		return false;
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
		return manifest.find("\"gcc/cxc-diagnostic-facts.inc\"") != std::string::npos &&
			   manifest.find("\"patches/11-gcc17-diagnostic-facts.patch\"") != std::string::npos;
	}
	return false;
}

void describe(const Request& request, const Strings& argv, const std::string& self)
{
	std::cout << "{\"schema\":\"cxc.driver.v1\",\"driver\":\"cxc\",\"version\":" << quoted(kVersion)
			  << ",\"upstream\":" << quoted(kUpstream) << ",\"backend\":" << quoted(request.engine)
			  << ",\"inProcess\":true,\"gnuDriver\":" << (hosted() ? "\"17-20261213\"" : "null")
			  << ",\"runtime\":" << quoted(request.runtime) << ",\"standard\":" << quoted(request.standard)
			  << ",\"executable\":" << quoted(self) << ",\"argv0\":" << quoted(argv.front())
			  << ",\"safety\":" << quoted(request.safety.empty() ? "legacy" : request.safety)
			  << ",\"safetyFrontend\":" << (request.engine == "native" ? "null" : "\"cxc.safety.v1\"")
			  << ",\"diagnosticFacts\":" << (request.engine == "gcc" && diagnostic_facts(self)
											  ? "\"cxc.diagnostic-facts.v1\"" : "null")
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
					  "  --print-plan [--json]           show the exact selected command without compiling\n"
					  "  --version [--json]              identify CXC and the selected compiler\n";

int run(const Strings& args)
{
	Request request;
	parse(request, args);
	const std::string self = program_path(args[0]);
	const std::string selected = choose(self, request);
	const Strings cmd = command(selected, request);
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
