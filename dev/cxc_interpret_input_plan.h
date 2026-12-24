// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstddef>
#include <ostream>
#include <string>
#include <vector>

namespace cxc { namespace interpretation {

struct InputLowering {
    std::string source;
    std::string lowir;
    std::vector<std::string> argv;
};

struct InputPlan {
    std::vector<InputLowering> files;
    std::string language;
    std::string error;
    bool supported() const { return error.empty() && !files.empty(); }
};

inline bool input_plan_starts(const std::string& s, const char* prefix) {
    return s.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
}

inline bool input_plan_value_option(const std::string& s) {
    // Match the native driver's separate-operand options. Their operands must
    // remain attached to the option even when they resemble source paths.
    static const char* const options[] = {
        "-o", "-D", "-U", "-I", "-L", "-l", "-isystem", "-iquote", "-include", "-imacros",
        "-isysroot", "--sysroot", "-MF", "-MT", "-MQ", "-B", "-Xclang", "-Xlinker", "-Xassembler", "-Xpreprocessor",
        "-x", "--target", "-target", "-fmodule-mapper", "-idirafter", "-iprefix", "-include-pch", "-resource-dir", "-A",
        "-F", "-e", "-R", "-T", "-Tbss", "-Tdata", "-Ttext", "-u", "-z", "-aux-info", "-dumpbase", "-dumpbase-ext",
        "-dumpdir", "-imultiarch", "-imultilib", "-iwithprefix", "-iwithprefixbefore", "-specs", "-wrapper", "--assert",
        "--define-macro", "--dump", "--dumpbase", "--dumpbase-ext", "--dumpdir", "--embed-directory", "--entry",
        "--for-assembler", "--for-linker", "--force-link", "--imacros", "--include", "--include-directory",
        "--include-directory-after", "--include-prefix", "--include-with-prefix", "--include-with-prefix-after",
        "--include-with-prefix-before", "--language", "--library-directory", "--output", "--prefix",
        "--print-file-name", "--print-prog-name", "--specs", "--undefine-macro", "--write-dependencies", "--write-user-dependencies"
    };
    for (const char* option : options) if (s == option) return true;
    return false;
}

inline bool input_plan_forbidden(const std::string& s) {
    return s == "-o" || input_plan_starts(s, "-o") || s == "--output" || input_plan_starts(s, "--output=") ||
        s == "-c" || s == "-S" || s == "-E" || s == "-M" || s == "-MM" || s == "-MD" || s == "-MMD" ||
        s == "-fsyntax-only" || s == "-fmodule-only" || s == "-fmodules" || s == "-fmodules-ts" ||
        input_plan_starts(s, "-fmodule-mapper") || input_plan_starts(s, "-fmodule-file") ||
        input_plan_starts(s, "-fmodule-header") || input_plan_starts(s, "-fmodule-output") ||
        s == "--precompile" || s == "-r" || s == "-shared" ||
        input_plan_starts(s, "--emit-") || s == "-emit-lowir" || s == "--target" || s == "-target" ||
        input_plan_starts(s, "--target=") || input_plan_starts(s, "-l") || input_plan_starts(s, "-L") ||
        input_plan_starts(s, "-Wl,") || s == "-Xlinker" || s == "--library-directory" ||
        input_plan_starts(s, "--library-directory=") || s == "--for-linker" || s == "--force-link";
}

inline std::string input_plan_language(const std::string& source) {
    const std::size_t slash = source.find_last_of("/\\");
    const std::size_t dot = source.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
    const std::string ext = source.substr(dot);
    if (ext == ".c") return "c";
    if (ext == ".C" || ext == ".cc" || ext == ".cpp" || ext == ".cxx" || ext == ".c++" || ext == ".CPP" ||
        ext == ".cppm" || ext == ".ixx" || ext == ".mpp" || ext == ".cxxm") return "c++";
    return {};
}

// frontend is the complete native argv, including argv[0]. rest_offset is the
// position at which the driver appended Request.rest. No filesystem access is
// performed. temporary_directory is a private directory owned by the caller.
inline InputPlan plan_interpret_inputs(const std::vector<std::string>& frontend,
                                       const std::vector<std::string>& rest,
                                       std::size_t rest_offset,
                                       const std::string& temporary_directory) {
    InputPlan plan;
    const auto fail = [&plan](const std::string& error) -> InputPlan {
        plan.files.clear();
        plan.error = error;
        return plan;
    };
    if (frontend.empty() || rest_offset == 0 || rest_offset > frontend.size() || rest.size() > frontend.size() - rest_offset)
        return fail("invalid native frontend argument range");
    for (std::size_t i = 0; i < rest.size(); ++i)
        if (frontend[rest_offset + i] != rest[i]) return fail("native frontend arguments do not match request");
    if (temporary_directory.empty()) return fail("missing temporary directory");

    std::vector<std::size_t> positions;
    std::string explicit_language, inferred_language;
    bool saw_language = false;
    for (std::size_t i = 0; i < rest.size(); ++i) {
        const std::string& arg = rest[i];
        if (arg.empty() || arg == "-" || arg == "--" || arg[0] == '@')
            return fail("stdin, response files and ambiguous input arguments are unsupported");
        if (input_plan_forbidden(arg)) return fail("output, link, target or emission overrides are unsupported");
        if (arg == "-x" || arg == "--language" || input_plan_starts(arg, "-x") || input_plan_starts(arg, "--language=")) {
            if (saw_language || !positions.empty()) return fail("multiple or position-dependent language selections are unsupported");
            saw_language = true;
            if (arg == "-x" || arg == "--language") {
                if (++i == rest.size()) return fail("missing language value");
                explicit_language = rest[i];
            } else if (input_plan_starts(arg, "--language=")) explicit_language = arg.substr(11);
            else explicit_language = arg.substr(2);
            if (explicit_language != "c" && explicit_language != "c++" && explicit_language != "none")
                return fail("only c, c++ and none language selections are supported");
            continue;
        }
        if (arg[0] == '-') {
            if (input_plan_value_option(arg)) {
                if (++i == rest.size()) return fail("missing native option value for " + arg);
            }
            continue;
        }
        const std::string language = saw_language && explicit_language != "none" ? explicit_language : input_plan_language(arg);
        if (language.empty()) return fail("cannot determine source language for " + arg + "; use -x c or -x c++");
        if (!inferred_language.empty() && inferred_language != language) return fail("mixed C and C++ inputs are unsupported");
        for (auto position : positions) if (rest[position] == arg) return fail("duplicate translation unit: " + arg);
        inferred_language = language;
        positions.push_back(i);
    }
    if (positions.empty()) return fail("interpret mode requires at least one explicit C or C++ source");
    if (positions.size() > 256) return fail("interpret mode supports at most 256 translation units");
    plan.language = inferred_language;
    for (std::size_t n = 0; n < positions.size(); ++n) {
        InputLowering file;
        file.source = rest[positions[n]];
        file.lowir = temporary_directory + (temporary_directory.back() == '/' || temporary_directory.back() == '\\' ? "" : "/") +
            "program-" + std::to_string(n) + ".lowir";
        file.argv.insert(file.argv.end(), frontend.begin(), frontend.begin() + rest_offset);
        std::size_t source_index = 0;
        for (std::size_t i = 0; i < rest.size(); ++i) {
            if (source_index < positions.size() && i == positions[source_index]) {
                if (source_index == n) file.argv.push_back(rest[i]);
                ++source_index;
            } else file.argv.push_back(rest[i]);
        }
        file.argv.insert(file.argv.end(), frontend.begin() + rest_offset + rest.size(), frontend.end());
        file.argv.push_back("--emit-lowir");
        file.argv.push_back("-o");
        file.argv.push_back(file.lowir);
        plan.files.push_back(file);
    }
    return plan;
}

inline void write_input_plan(std::ostream& out, const InputPlan& plan) {
    if (!plan.supported()) { out << "Unsupported input plan: " << plan.error << '\n'; return; }
    for (const auto& file : plan.files) {
        out << "Source: " << file.source << '\n' << "LowIR: " << file.lowir << '\n';
        for (std::size_t i = 0; i < file.argv.size(); ++i) {
            out << '"';
            for (unsigned char c : file.argv[i]) {
                if (c == '"' || c == '\\') out << '\\' << static_cast<char>(c);
                else if (c == '\n') out << "\\n";
                else if (c == '\r') out << "\\r";
                else if (c == '\t') out << "\\t";
                else if (c < 32) {
                    static const char hex[] = "0123456789abcdef";
                    out << "\\u00" << hex[c >> 4] << hex[c & 15];
                } else out << static_cast<char>(c);
            }
            out << "\"\n";
        }
    }
}

} } // namespace cxc::interpretation
