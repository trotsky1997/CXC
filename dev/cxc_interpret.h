// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "cxc_platform.h"
#include "cxc_interpret_input_plan.h"
#include "src/driver/interpret_module_report.h"
#if defined(__linux__) && __STDC_HOSTED__
#include "../sdk/runtime/include/cx/linux_wait_status.hpp"
#endif
#include <algorithm>
#if !defined(_WIN32) && __STDC_HOSTED__
#include <sys/wait.h>
#elif !__STDC_HOSTED__
#include <cx/native_process_linux.hpp>
#endif

namespace cxc { namespace interpretation {
inline std::string quote(const std::string& value) {
    return output::quote_raw(value);
}
inline std::string component(const std::string& self, const char* name) {
    const auto slash = self.find_last_of("/\\");
    const auto directory = slash == std::string::npos ? std::string(".") : self.substr(0, slash);
    return directory + "/" + name
#ifdef _WIN32
        + ".exe"
#endif
        ;
}
inline int failure(const std::string& message, bool json, const std::string& phase = "invocation",
                   int status = 2, const std::string& diagnostics = {}) {
    if (json) (void)output::write_report(output::stdout_sink(),
        "{\"format\":\"cxc.interpret.v1\",\"mode\":\"interpret\",\"ok\":false,\"error\":{\"code\":",
        quote(phase),",\"message\":",quote(message),",\"rawDiagnostics\":",quote(diagnostics),",\"location\":null}}\n");
    else {
        (void)output::write_report(output::stderr_sink(),"cxc: ",message,'\n');
        if(!diagnostics.empty())(void)output::write_report(output::stderr_sink(),diagnostics);
    }
    return status;
}
inline int run_component(const Strings& arguments,const char* const* environment=nullptr) {
    if (arguments.empty() || !executable(arguments.front())) { (void)output::write_report(output::stderr_sink(),"cxc: execution component is not installed beside this compiler\n"); return 2; }
#ifdef _WIN32
    // Borrow the normal streams only to make the existing owned duplicate-handle
    // list; the Capture must never close the caller's FILE objects.
    Capture borrowed;
    borrowed.out = stdout; borrowed.err = stderr;
    ChildHandles handles;
    const bool inherited = handles.inherit(borrowed);
    borrowed.out = borrowed.err = nullptr;
    if (!inherited) { (void)output::write_report(output::stderr_sink(),"cxc: cannot inherit component stdio\n"); return 2; }
    STARTUPINFOEXW startup = {};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = handles.streams[0];
    startup.StartupInfo.hStdOutput = handles.streams[1];
    startup.StartupInfo.hStdError = handles.streams[2];
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<unsigned char> storage(size);
    startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &size)) { (void)output::write_report(output::stderr_sink(),"cxc: cannot prepare component launch\n"); return 2; }
    std::wstring command = child_arguments(arguments);
    PROCESS_INFORMATION child = {};
    const bool started = UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
        handles.streams, sizeof(handles.streams), nullptr, nullptr) &&
        CreateProcessW(wide(arguments.front()).c_str(), &command[0], nullptr, nullptr, TRUE,
            EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &startup.StartupInfo, &child);
    DeleteProcThreadAttributeList(startup.lpAttributeList);
    if (!started) { (void)output::write_report(output::stderr_sink(),"cxc: cannot launch execution component\n"); return 2; }
    CloseHandle(child.hThread);
    DWORD status = 2;
    const bool waited = WaitForSingleObject(child.hProcess, INFINITE) == WAIT_OBJECT_0 && GetExitCodeProcess(child.hProcess, &status);
    CloseHandle(child.hProcess);
    return waited ? static_cast<int>(status) : 2;
#elif __STDC_HOSTED__
    (void)environment;
    const auto child = fork();
    if (child < 0) { (void)output::write_report(output::stderr_sink(),"cxc: cannot start execution component\n"); return 2; }
    if (child == 0) {
        std::vector<char*> argv;
        for (const auto& argument : arguments) argv.push_back(const_cast<char*>(argument.c_str()));
        argv.push_back(nullptr);
        execv(argv.front(), argv.data());
        _exit(127);
    }
    int status = 0; pid_t waited;
    do { waited = waitpid(child, &status, 0); } while (waited < 0 && errno == EINTR);
    if (waited != child) return 2;
#if defined(__linux__)
    return cx::rt::decode_linux_wait_status(status);
#else
    return WIFEXITED(status) ? WEXITSTATUS(status) : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 2;
#endif
#else
    // Actual Native startup supplies the inherited envp explicitly. No
    // ambient getenv/environ reconstruction and no allocation in the child.
    if(!environment||arguments.size()>4096) {
        (void)output::write_report(output::stderr_sink(),"cxc: Native execution component argument/environment scope is invalid\n");
        return 2;
    }
    std::size_t environment_count=0;
    while(environment_count<4096&&environment[environment_count])++environment_count;
    if(environment[environment_count]) {
        (void)output::write_report(output::stderr_sink(),"cxc: Native execution component environment exceeds scope\n");
        return 2;
    }
    std::vector<char*> argv;
    std::vector<std::size_t> extents;
    argv.reserve(arguments.size()+1);extents.reserve(arguments.size());
    for(const auto& argument:arguments) {
        argv.push_back(const_cast<char*>(argument.c_str()));
        extents.push_back(argument.size()+1);
    }
    argv.push_back(nullptr);
    int exit_status=2;
    cx::native::ComponentLaunchStage phase=cx::native::ComponentLaunchStage::validation;
    const int error=cx::native::run_interpreter_component(argv.data(),extents.data(),arguments.size(),
        environment,environment_count,exit_status,phase);
    if(error==0)return exit_status;
    if(phase==cx::native::ComponentLaunchStage::fork)
        (void)output::write_report(output::stderr_sink(),"cxc: cannot start execution component\n");
    else if(phase==cx::native::ComponentLaunchStage::executable)
        (void)output::write_report(output::stderr_sink(),"cxc: Native pinned execution component rejected (errno ",
            static_cast<unsigned long long>(-static_cast<long long>(error)),")\n");
    else if(phase==cx::native::ComponentLaunchStage::wait)
        (void)output::write_report(output::stderr_sink(),"cxc: cannot wait for execution component (errno ",
            static_cast<unsigned long long>(-static_cast<long long>(error)),")\n");
    else
        (void)output::write_report(output::stderr_sink(),"cxc: Native execution component argv/environment scope rejected\n");
    return 2;
#endif
}
inline int module_failure(const driver::InterpretModuleIssue& issue,const std::string& source,
    bool json,int status,const std::string& diagnostics) {
    const std::string message="native C++ interpretation does not load "+issue.kind+
        (issue.name.empty()?std::string{}:" "+issue.name)+" in "+source;
    if(!json)return failure(message,false,"unsupported",status,diagnostics);
    (void)output::write_report(output::stdout_sink(),
        "{\"format\":\"cxc.interpret.v1\",\"mode\":\"interpret\",\"ok\":false,\"error\":{"
        "\"code\":\"unsupported\",\"phase\":\"module\",\"feature\":",quote(issue.kind),
        ",\"message\":",quote(message),",\"translationUnit\":",quote(source),
        ",\"module\":{\"name\":",quote(issue.name),",\"exported\":",issue.exported?"true":"false",
        ",\"identity\":null},\"location\":{\"file\":",quote(issue.file),
        ",\"line\":",static_cast<unsigned long long>(issue.line),",\"column\":",static_cast<unsigned long long>(issue.column),
        "},\"rawDiagnostics\":",quote(diagnostics),"}}\n");
    return status;
}
inline std::string captured(FILE* input) {
    std::fflush(input);
    if (std::fseek(input, 0, SEEK_SET)) return {};
    std::string text; char block[8192];
    while (const auto count = std::fread(block, 1, sizeof(block), input)) {
        if (text.size() + count > 16u * 1024u * 1024u) { text += "\n[compiler output truncated]\n"; break; }
        text.append(block, count);
    }
    return text;
}
struct LoweringFiles {
    Capture streams;
    Strings lowirs;
    bool prepare() { return streams.prepare(); }
    ~LoweringFiles() {
        for (const auto& lowir : lowirs) {
#ifdef _WIN32
        DeleteFileW(wide(lowir).c_str());
#elif __STDC_HOSTED__
        unlink(lowir.c_str());
#else
        (void)cx::native::remove_capture_file(lowir.c_str(),lowir.size()+1);
#endif
        }
    }
};
#ifdef _WIN32
struct FrontendStreams {
    int previous[2] = {-1, -1};
    static void flush() { std::cout.flush(); std::cerr.flush(); std::fflush(nullptr); }
    bool start(const Capture& capture) {
        flush(); previous[0] = _dup(_fileno(stdout)); previous[1] = _dup(_fileno(stderr));
        return previous[0] >= 0 && previous[1] >= 0 && _dup2(_fileno(capture.out), _fileno(stdout)) == 0 &&
            _dup2(_fileno(capture.err), _fileno(stderr)) == 0;
    }
    bool restore() {
        flush(); bool ok = true;
        for (int i = 0; i != 2; ++i) if (previous[i] >= 0) {
            if (_dup2(previous[i], i + 1)) ok = false;
            _close(previous[i]); previous[i] = -1;
        }
        return ok;
    }
    ~FrontendStreams() { restore(); }
};
#else
typedef Redirect FrontendStreams;
#endif
inline std::string arguments_json(const Strings& arguments) {
    std::string result = "[";
    for (std::size_t i = 0; i < arguments.size(); ++i) { if (i) result += ','; result += quote(arguments[i]); }
    return result + ']';
}
template<class Request>
int execute(Request& request, Strings frontend, const std::string& self, int (*native)(int, char**),const char* const* environment=nullptr) {
    if (!request.error.empty()) return failure(request.error, request.json);
    const auto interpreter = component(self, "cxc-interpreter");
    if (request.version) {
        auto& out=output::stdout_sink();
        if(request.json) (void)output::write_report(out,
            "{\"format\":\"cxc.interpret.capabilities/1\",\"mode\":\"interpret\",\"backend\":\"native\",\"machineCode\":false,\"componentPresent\":",
            executable(interpreter)?"true":"false",",\"zeroArgumentEntry\":true,\"entryArguments\":true,\"entryArgumentMode\":\"typed-scalars-or-owned-argv\",\"cArgv\":true,\"programArgumentsMax\":256,\"programEntry\":\"fixed (i32, target ptr) -> i32\",\"sourceLanguages\":[\"c\",\"c++\"],\"multipleSources\":true,\"maxTranslationUnits\":256,\"namedModules\":false,\"standardLibraryImport\":false,\"fullCppSemantics\":false}\n");
        else (void)output::write_report(out,"CXC native C/C++ LowIR interpretation (partial, typed scalars and owned program argv)\n");
        return output::good(out)?0:2;
    }
    if (request.end_options || request.internal_link)
        return failure("interpret mode requires explicit same-language native sources and no link stage; use --interpret-arg KIND:VALUE or explicit --interpret-argv", request.json);
    if (request.compile_device == "gpu")
        return failure("the LowIR interpreter executes CPU scalar instructions", request.json);
    Strings execution(1, interpreter);
    execution.insert(execution.end(), request.interpreter_arguments.begin(), request.interpreter_arguments.end());
    if (request.json) execution.push_back("--json");
    if (request.plan) {
        const auto plan = plan_interpret_inputs(frontend, request.rest, request.frontend_rest_offset, "<temporary>");
        if (!plan.supported()) return failure(plan.error, request.json);
        for (const auto& file : plan.files) execution.push_back(file.lowir);
        auto& out=output::stdout_sink();
        if(request.json) {
            if(!output::write_report(out,"{\"format\":\"cxc.interpret.plan.v1\",\"mode\":\"interpret\",\"machineCode\":false,\"sourceCount\":",
                static_cast<unsigned long long>(plan.files.size()),",\"language\":",quote(plan.language),",\"frontendArgv\":",
                arguments_json(plan.files.front().argv),",\"frontendCommands\":["))return 2;
            for(std::size_t i=0;i<plan.files.size();++i) {
                if(i&&!output::write_report(out,','))return 2;
                const auto& file=plan.files[i];
                if(!output::write_report(out,"{\"source\":",quote(file.source),",\"lowir\":",quote(file.lowir),
                    ",\"argv\":",arguments_json(file.argv),'}'))return 2;
            }
            (void)output::write_report(out,"],\"capabilities\":{\"namedModules\":false,\"standardLibraryImport\":false},\"interpreterArgv\":",arguments_json(execution),"}\n");
        } else {
            if(!write_input_plan(out,plan)||!output::write_report(out,"-- interpreter --\n"))return 2;
            for(const auto& arg:execution)if(!output::write_raw_quote(out,arg)||!output::write_report(out,'\n'))return 2;
        }
        return output::good(out)?0:2;
    }
    if (!executable(interpreter)) return failure("cxc-interpreter is not installed beside this CXC executable", request.json);
    LoweringFiles files;
    if (!files.prepare()) return failure("cannot create private LowIR lowering files", request.json);
    auto plan=plan_interpret_inputs(frontend,request.rest,request.frontend_rest_offset,files.streams.directory);
    if(!plan.supported())return failure(plan.error,request.json);
    for(const auto& file:plan.files)files.lowirs.push_back(file.lowir);
    for(auto& file:plan.files) {
        driver::InterpretModuleCapture module;
        Capture capture;
        if(!capture.prepare())return failure("cannot create per-source lowering diagnostics",request.json,"lowering");
        std::vector<char*> argv;
        for(auto& argument:file.argv)argv.push_back(const_cast<char*>(argument.c_str()));
        argv.push_back(nullptr);
        FrontendStreams streams;
        if(!streams.start(capture)) {
            streams.restore();
            return failure("cannot capture native lowering for "+file.source,request.json,"lowering");
        }
        const auto status=native(static_cast<int>(file.argv.size()),argv.data());
        if(!streams.restore())return failure("cannot restore interpretation stdio",request.json,"lowering");
        const auto diagnostics=captured(capture.err),output=captured(capture.out);
        if(status) {
            if(module.issue.present)return module_failure(module.issue,file.source,request.json,status,diagnostics+output);
            return failure("native "+plan.language+" lowering failed for "+file.source,
                request.json,"lowering",status,diagnostics+output);
        }
        if(!diagnostics.empty())(void)output::write_report(output::stderr_sink(),diagnostics);
    }
    for(const auto& lowir:files.lowirs)execution.push_back(lowir);
    return run_component(execution,environment);
}
} }
