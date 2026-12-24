// SPDX-License-Identifier: Apache-2.0
#include "engine.hpp"
#include "host_io.hpp"
#include "cli_support.hpp"
#include "entry_arguments.hpp"
#include "program_arguments.hpp"
#include "lowir/text_reader.h"
#include "../../cxc_platform.h"
#include <charconv>
#include <algorithm>
#include <csignal>
#include <iterator>
#include <limits>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using namespace cxc::interpret;
#ifdef _WIN32
struct BinaryStdio {
    int in=-1,out=-1;
    bool start() {
        in=_setmode(_fileno(stdin),_O_BINARY);
        out=_setmode(_fileno(stdout),_O_BINARY);
        return in!=-1&&out!=-1;
    }
    ~BinaryStdio() {
        if(out!=-1) { std::cout.flush(); std::fflush(stdout); _setmode(_fileno(stdout),out); }
        if(in!=-1)_setmode(_fileno(stdin),in);
    }
};
#endif
struct Options {
    std::string entry = "main";
    Limits limits;
    std::size_t max_output = 1024 * 1024;
    std::size_t max_input = 16u * 1024u * 1024u;
    bool json = false, help = false, capabilities = false, version = false;
    bool argv = false, program_name_explicit = false;
    std::string program_name;
    std::vector<std::string> files;
    std::vector<std::string> entry_arguments;
    std::vector<std::string> program_arguments;
};
volatile std::sig_atomic_t interrupted = 0;
void interrupt(int signal) { interrupted = 1; std::signal(signal, interrupt); }
bool number(std::string_view text, std::uint64_t& value) {
    if (text.empty()) return false;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}
bool parse(const cxc::Strings& arguments, Options& options, std::string& error) {
    bool filenames = false;
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const auto& argument = arguments[i];
        if (filenames) { options.files.push_back(argument); continue; }
        if (argument == "--") { filenames = true; continue; }
        if (argument == "--json") { options.json = true; continue; }
        if (argument == "--help" || argument == "-h") { options.help = true; continue; }
        if (argument == "--version") { options.version = true; continue; }
        if (argument == "--capabilities") { options.capabilities = true; continue; }
        if (argument == "--argv") { options.argv = true; continue; }
        if (argument == "-") { options.files.push_back(argument); continue; }
        if (!argument.starts_with('-')) { options.files.push_back(argument); continue; }
        const auto equal = argument.find('=');
        const auto flag = argument.substr(0, equal);
        if (flag != "--arg" && flag != "--program-arg" && flag != "--program-name" && flag != "--entry" && flag != "--max-steps" && flag != "--max-depth" && flag != "--max-memory" && flag != "--max-objects" && flag != "--max-output" && flag != "--max-input") {
            error = "unknown option: " + flag; return false;
        }
        std::string value;
        if (equal != std::string::npos) value = argument.substr(equal + 1);
        else if (i + 1 < arguments.size()) value = arguments[++i];
        else { error = "missing value for " + flag; return false; }
        if (flag == "--program-name") {
            if (options.program_name_explicit) { error = "specify program name only once"; return false; }
            options.program_name = std::move(value); options.program_name_explicit = true; continue;
        }
        if (flag == "--program-arg") {
            if (options.program_arguments.size() >= ProgramArguments::max_arguments) {
                error = "program argument count exceeds 256"; return false;
            }
            options.program_arguments.push_back(std::move(value)); continue;
        }
        if(flag=="--arg") {
            if(options.entry_arguments.size()>=256) { error="entry argument count exceeds 256"; return false; }
            options.entry_arguments.push_back(std::move(value)); continue;
        }
        if (flag == "--entry") {
            if (value.empty()) { error = "entry must be nonempty"; return false; }
            options.entry = value; continue;
        }
        std::uint64_t parsed = 0;
        if (!number(value, parsed)) { error = "invalid resource budget for " + flag; return false; }
        if (flag == "--max-steps") options.limits.max_steps = parsed;
        else {
            if (parsed > std::numeric_limits<std::size_t>::max()) { error = "budget exceeds this host's size range"; return false; }
            if (flag == "--max-depth") options.limits.max_call_depth = static_cast<std::size_t>(parsed);
            if (flag == "--max-memory") options.limits.memory.max_bytes = static_cast<std::size_t>(parsed);
            if (flag == "--max-objects") options.limits.memory.max_objects = static_cast<std::size_t>(parsed);
            if (flag == "--max-output") options.max_output = static_cast<std::size_t>(parsed);
            if (flag == "--max-input") options.max_input = static_cast<std::size_t>(parsed);
        }
    }
    if (options.argv && !options.entry_arguments.empty()) {
        error = "--argv and typed --arg values are mutually exclusive"; return false;
    }
    if (!options.argv && (options.program_name_explicit || !options.program_arguments.empty())) {
        error = "--program-name and --program-arg require --argv"; return false;
    }
    if (!options.help && !options.version && !options.capabilities && options.files.empty()) {
        error = "provide LowIR files, or - for one stdin unit"; return false;
    }
    if (std::find(options.files.begin(), options.files.end(), "-") != options.files.end() && options.files.size() != 1) {
        error = "stdin LowIR must be the only input unit"; return false;
    }
    if (options.argv && !options.program_name_explicit && !options.files.empty()) {
        const auto& input = options.files.front();
        const auto slash = input.find_last_of("/\\");
        options.program_name = input == "-" ? "<stdin>" : input.substr(slash == std::string::npos ? 0 : slash + 1);
    }
    return true;
}
int failure(const Error& error, bool json, int status = 1, std::string_view program_output = {}) {
    if (json) {
        std::cout << "{\"format\":\"cxc.interpret.v1\",\"mode\":\"interpret\",\"ok\":false,\"error\":";
        cli::error(std::cout, error);
        std::cout << ",\"stdout\":"; cli::string(std::cout, program_output);
        std::cout << ",\"stdoutBytesHex\":"; cli::bytes_hex(std::cout, program_output);
        std::cout << "}\n";
    } else {
        std::cerr << "cxc-interpreter[" << cli::error_name(error.code) << "]: ";
        if (!error.source_file.empty()) {
            std::cerr << error.source_file;
            if (error.location.line) std::cerr << ':' << error.location.line;
            if (error.location.column) std::cerr << ':' << error.location.column;
            std::cerr << ": ";
        }
        std::cerr << error.message << '\n';
    }
    return status;
}
int run(const cxc::Strings& arguments) {
    Options options; std::string message;
    if (!parse(arguments, options, message)) return failure({ErrorCode::malformed, message}, options.json, 2);
    if (options.help) {
        std::cout << "Usage: cxc-interpreter [--json] [--entry NAME] [--max-steps N]\n"
                     "       [--max-depth N] [--max-memory BYTES] [--max-objects N] [--max-output BYTES] [--max-input BYTES] FILE.lowir...\n"
                     "       [--arg KIND:VALUE]...  explicit scalar function parameters\n"
                     "       [--argv [--program-name TEXT] [--program-arg TEXT]...]  owned C main arguments\n"
                     "       cxc-interpreter [options] -\n"
                     "       cxc-interpreter --capabilities | --version\n";
        return 0;
    }
    if (options.version) { std::cout << "CXC LowIR interpreter 1\n"; return 0; }
    if (options.capabilities) {
        std::cout << "{\"format\":\"cxc.interpreter.capabilities/1\",\"input\":\"typed-lowir\","
                     "\"mode\":\"interpret\",\"machineCode\":false,\"entryArguments\":true,\"entryArgumentMode\":\"typed-scalars-or-owned-argv\",\"cArgv\":true,"
                     "\"programEntry\":\"fixed (i32, target ptr) -> i32\",\"programArgumentsMax\":256,\"argvMemory\":\"owned-symbolic-pointers\","
                     "\"hostCalls\":[\"putchar\",\"puts\",\"getchar\",\"cx_read_bytes\",\"cx_read_line\",\"cx_write_bytes\",\"cx_write_string\"],"
                     "\"programInput\":\"non-json-only-bounded-raw-bytes\",\"jsonProgramOutput\":\"stdout-and-stdoutBytesHex\","
                     "\"multipleLowirUnits\":true,\"memoryStreams\":\"owning-explicit-handles\",\"wcstok\":\"32-bit-wide-symbolic-state\","
                     "\"globals\":\"typed-data-and-symbolic-pointers\",\"startupFinalizers\":\"supported-subset\","
                     "\"indirectCalls\":\"explicit-signature-symbolic-function-identity\",\"cppAllocation\":\"owned-basic-new-delete\","
                     "\"localStatics\":\"single-executor-guard-retry-and-atexit\","
                     "\"exceptions\":\"frontend-cxa-rtti-public-nonvirtual-base-and-catch-all\",\"raiiCleanup\":\"frontend-lowered-regions\","
                     "\"memoryCalls\":[\"memcpy\",\"memmove\",\"memset\",\"memcmp\",\"strlen\"],"
                     "\"scalarKinds\":[\"i1\",\"i8\",\"u8\",\"i16\",\"u16\",\"i32\",\"u32\",\"i64\",\"f32\",\"f64\"],"
                     "\"memory\":\"bounded-interpreter-objects\",\"cancellation\":\"between-instructions\","
                     "\"fullCppSemantics\":false}\n";
        return 0;
    }
    std::vector<RuntimeValue> entry_arguments;
    for(std::size_t index=0;index<options.entry_arguments.size();++index) {
        auto value=cli::entry_argument(options.entry_arguments[index]);
        if(!value) {
            value.error.message="entry argument "+std::to_string(index)+": "+value.error.message;
            return failure(value.error,options.json,2);
        }
        entry_arguments.emplace_back(*value);
    }
    lowir::Program program;
    bool read = false;
    if (options.files.size() == 1 && options.files.front() == "-") {
        const std::string text{std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>()};
        read = lowir::read_program_text(program, text, "<stdin>", message);
    } else read = lowir::read_program_files(program, options.files, message);
    if (!read) return failure({ErrorCode::malformed, message}, options.json);
    interrupted = 0;
    const auto previous = std::signal(SIGINT, interrupt);
    struct Restore { decltype(previous) value; ~Restore() { if (value != SIG_ERR) std::signal(SIGINT, value); } } restore{previous};
#ifdef _WIN32
    BinaryStdio binary;
    if(!options.json&&!binary.start())return failure({ErrorCode::trap,"cannot select raw program stdio"},options.json);
#endif
    std::string program_output;
    HostIO host_io([&](std::uint8_t byte) -> Result<bool> {
        if (options.json) program_output.push_back(static_cast<char>(byte));
        else {
            std::cout.put(static_cast<char>(byte));
            if (!std::cout) return Result<bool>::failure(ErrorCode::trap, "program stdout failed");
        }
        return Result<bool>::success(true);
    }, [&]() -> Result<int> {
        if (options.json) return Result<int>::failure(ErrorCode::unsupported, "JSON interpretation does not read program stdin");
        const auto byte = std::cin.get();
        if (std::cin.bad()) return Result<int>::failure(ErrorCode::trap, "program stdin failed");
        return Result<int>::success(byte == std::char_traits<char>::eof() ? -1 : static_cast<unsigned char>(byte));
    }, options.max_output, options.max_input);
    Engine engine(program, options.limits, [] { return interrupted != 0; }, &host_io);
    const auto execution = options.argv
        ? engine.run_argv(options.entry, options.program_name, options.program_arguments)
        : engine.run(options.entry, entry_arguments);
    if (!execution) return failure(execution.error, options.json, 1, program_output);
    if (options.json) {
        std::cout << "{\"format\":\"cxc.interpret.v1\",\"mode\":\"interpret\",\"ok\":true,\"entry\":";
        cli::string(std::cout, options.entry);
        std::cout << ",\"argumentMode\":"; cli::string(std::cout, options.argv ? "argv" : "typed-scalars");
        if (options.argv) {
            std::cout << ",\"argc\":" << options.program_arguments.size() + 1 << ",\"argv\":[";
            cli::string(std::cout, options.program_name);
            for (const auto& argument : options.program_arguments) { std::cout << ','; cli::string(std::cout, argument); }
            std::cout << ']';
        }
        std::cout << ",\"arguments\":[";
        for(std::size_t index=0;index<entry_arguments.size();++index) {
            if(index) std::cout << ',';
            cli::scalar(std::cout,std::get<Scalar>(entry_arguments[index]));
        }
        std::cout << ']';
        std::cout << ",\"instructions\":" << execution->instructions;
        std::cout << ",\"stdout\":"; cli::string(std::cout, program_output);
        std::cout << ",\"stdoutBytesHex\":"; cli::bytes_hex(std::cout, program_output);
        if (const auto* scalar = std::get_if<Scalar>(&execution->returned)) {
            std::cout << ",\"type\":"; cli::string(std::cout, cli::type_name(*scalar));
            std::cout << ",\"value\":"; cli::scalar_value(std::cout, *scalar);
            std::cout << ",\"result\":"; cli::scalar(std::cout, *scalar);
        } else if (const auto* address = std::get_if<Address>(&execution->returned)) {
            std::cout << ",\"type\":\"interpreter-address\",\"value\":{\"allocation\":" << address->allocation
                      << ",\"generation\":" << address->generation << ",\"offset\":" << address->offset << '}';
        } else {
            std::cout << ",\"type\":\"stack-mark\",\"value\":null";
        }
        std::cout << "}\n";
    } else if (const auto* scalar = std::get_if<Scalar>(&execution->returned)) {
        std::cout << cli::type_name(*scalar) << ' ' << cli::render(*scalar) << '\n';
    } else if (const auto* address = std::get_if<Address>(&execution->returned)) {
        std::cout << "interpreter-address allocation=" << address->allocation << " generation=" << address->generation << " offset=" << address->offset << '\n';
    } else {
        std::cout << "stack-mark\n";
    }
    return 0;
}
}
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    cxc::Strings arguments;
    for (int i = 0; i < argc; ++i) arguments.push_back(cxc::narrow(argv[i]));
    return run(arguments);
}
#else
int main(int argc, char** argv) { return run(cxc::Strings(argv, argv + argc)); }
#endif
