#pragma once

// The --help texts of the course tools: the contract flags of each tool.
// The scaffolds print the same text, and `--help` is not graded, so a tool
// may list more. The course solution builds on this header as shipped.

inline const char* abimangle_help_text()
{
	return "usage: abimangle -o <outfile> <abi-facts-file>...\n"
		   "\n"
		   "query flags:\n"
		   "  --help, -h\n";
}

inline const char* cppgm_help_text()
{
	return "usage: cppgm --emit-ast -o <outfile> <srcfile>...\n"
		   "   or: cppgm --emit-types -o <outfile> <srcfile>...\n"
		   "   or: cppgm --emit-semantics -o <outfile> <srcfile>...\n"
		   "   or: cppgm --emit-lowir -o <outfile> <srcfile>...\n"
		   "   or: cppgm -c [options] <srcfile-or-lowirfile>...\n"
		   "   or: cppgm -E [options] <srcfile>...\n"
		   "   or: cppgm [options] <input>...\n"
		   "\n"
		   "emit-mode flags (every --emit-* mode):\n"
		   "  -x c++ / -x c      input language (optional C assignment)\n"
		   "  -std=c17 / -std=gnu17  C input profile\n"
		   "  -I <dir> / -I<dir>  user include search path\n"
		   "  -D <macro> / -D<macro>\n"
		   "  -U <macro> / -U<macro>\n"
		   "  --hosted            the host compiler's include paths and predefined macros, as -c uses\n"
		   "  -O0 / -O1 / -O2 / -O3  (--emit-lowir) the LowIR optimizer\n"
		   "  -g0 / -gline-tables-only  (--emit-lowir) debug locations\n"
		   "\n"
		   "query flags:\n"
		   "  --help, -h\n"
		   "  --version\n"
		   "  -v\n"
		   "  -dumpmachine\n"
		   "  -dumpversion\n"
		   "  -print-search-dirs\n"
		   "\n"
		   "driver flags:\n"
		   "  -E                  preprocess only\n"
		   "  -E -dM              dump active macro definitions\n"
		   "  -E -H               show included headers on standard error\n"
		   "  -c                  compile only\n"
		   "  --internal-link     use cppgm's internal linker for a native executable\n"
		   "  --emit-link-facts=<path>  write device work from a successful internal ELF link as JSON\n"
		   "  -o <outfile>        explicit output path\n"
		   "  -I <dir> / -I<dir>  user include search path\n"
		   "  -iquote <dir>       quoted include search path\n"
		   "  -isystem <dir>      system include search path\n"
		   "  -nostdinc           no standard include search paths\n"
		   "  -nostdinc++         omit the standard C++ include paths\n"
		   "  --gcc-install-dir=<dir>  GCC installation that has the standard headers\n"
		   "  -D <macro> / -D<macro>\n"
		   "  -U <macro> / -U<macro>\n"
		   "  -include <file>\n"
		   "  -L <dir> / -L<dir>\n"
		   "  -l <name> / -l<name>\n"
		   "  -O0 / -O1 / -O2 / -O3 (default: -O0)\n"
		   "  -mpopcnt / -mno-popcnt  enable/disable the population-count ISA\n"
		   "  -g0 / -gline-tables-only\n"
		   "  -stdlib <name> / -stdlib=<name>\n"
		   "  --target <target>   linux, macos, wasm32-unknown-unknown, wasm32-wasip1,\n"
		   "                      wasm64-unknown-unknown (experimental)\n"
		   "  --sysroot <dir>    Wasm target headers and runtime libraries\n"
		   "  -resource-dir <dir>  supplied target builtin headers and compiler runtime\n"
		   "  --export <name>    export a Wasm function\n";
}

inline const char* lowir_help_text()
{
	return "usage: lowir -o <outfile> <lowirfile>...\n"
		   "   or: lowir --exercise <sum|swap|call> -o <outfile>\n"
		   "\n"
		   "query flags:\n"
		   "  --help, -h\n"
		   "\n"
		   "required flags:\n"
		   "  -o <outfile>\n";
}

inline const char* lowir2native_help_text()
{
	return "usage: lowir2native -o <outfile> <lowirfile>...\n"
		   "   or: lowir2native -O0 -o <outfile> <lowirfile>...\n"
		   "   or: lowir2native -O1 -o <outfile> <lowirfile>...\n"
		   "   or: lowir2native -O2 -o <outfile> <lowirfile>...\n"
		   "   or: lowir2native -O3 -o <outfile> <lowirfile>...\n"
		   "   or: lowir2native --dump-machine-ir <mirfile> <lowirfile>...\n"
		   "   or: lowir2native -o <outfile> --dump-machine-ir <mirfile> <lowirfile>...\n"
		   "\n"
		   "query flags:\n"
		   "  --help, -h\n"
		   "\n"
		   "driver flags:\n"
		   "  -O0 / -O1 / -O2 / -O3\n"
		   "  -o <outfile>\n"
		   "  Wasm inputs may also include relocatable objects and archives.\n"
		   "  --target <target>   native target or wasm32 profile\n"
		   "  --sysroot <dir>    Wasm runtime libraries and WASI command startup\n"
		   "  -resource-dir <dir>  supplied compiler runtime\n"
		   "  --export <name>    export a Wasm function\n"
		   "  --stats\n"
		   "  --dump-machine-ir <mirfile>\n";
}

inline const char* lowiropt_help_text()
{
	return "usage: lowiropt -O0 -o <outfile> <lowirfile>...\n"
		   "   or: lowiropt -O1 -o <outfile> <lowirfile>...\n"
		   "   or: lowiropt -O2 -o <outfile> <lowirfile>...\n"
		   "   or: lowiropt -O3 -o <outfile> <lowirfile>...\n"
		   "\n"
		   "query flags:\n"
		   "  --help, -h\n"
		   "\n"
		   "required flags:\n"
		   "  -O0 / -O1 / -O2 / -O3\n"
		   "  -o <outfile>\n";
}
