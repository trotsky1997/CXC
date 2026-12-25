#pragma once
#include <string>

namespace driver {
// Separate-value option spellings shared by CXC and native dispatch.
inline bool takes_value(const std::string& arg)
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
		"--write-user-dependencies", "-std", "--std", "-stdlib", "--inline-limit", "--witness",
		"--witness-debug", "--export", "-embed-dir", "--embed-dir", "--embed-directory" };
	for (const char* flag : options)
		if (arg == flag)
			return true;
	return false;
}

}
