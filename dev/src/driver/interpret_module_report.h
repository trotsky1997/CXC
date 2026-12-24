// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <string>
#include <utility>

namespace driver {
struct InterpretModuleIssue {
    bool present=false,exported=false;
    std::string kind,name,file;
    uint64_t line=0,column=0;
};
// The in-process CXC driver borrows this sink for exactly one lowering call.
// Its strings are owned copies, so the SyntaxUnit may be released normally.
inline InterpretModuleIssue*& interpret_module_sink() {
    static thread_local InterpretModuleIssue* sink=nullptr;
    return sink;
}
class InterpretModuleCapture {
    InterpretModuleIssue* previous_;
public:
    InterpretModuleIssue issue;
    InterpretModuleCapture():previous_(interpret_module_sink()) {interpret_module_sink()=&issue;}
    ~InterpretModuleCapture() {interpret_module_sink()=previous_;}
    InterpretModuleCapture(const InterpretModuleCapture&)=delete;
    InterpretModuleCapture& operator=(const InterpretModuleCapture&)=delete;
};
inline void record_interpret_module_issue(InterpretModuleIssue issue) {
    if(auto* sink=interpret_module_sink())*sink=std::move(issue);
}
}
