// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "cli_value_options.h"
#include <set>
#include <string>
#include <vector>
namespace driver {
// A hosted -c invocation with several module units writes one object per basename.
// Refuse an ambiguous batch up front, before GNU can overwrite the first unit's object.
inline std::string module_batch_conflict(const std::vector<std::string>& args)
{
    bool compile=false, modules=false, ended=false;
    std::set<std::string> outputs;
    std::string conflict, language;
    for (size_t i=0;i<args.size();++i) {
        const auto& a=args[i];
        if (!ended && a=="--") { ended=true; continue; }
        if (!ended && a=="-c") { compile=true; continue; }
        if (!ended && (a=="-fmodules" || a=="-fmodules-ts")) { modules=true; continue; }
        if (!ended && (a=="-fno-modules" || a=="-fno-modules-ts")) { modules=false; continue; }
        if (!ended && takes_value(a)) {
            if (i+1<args.size()) { if (a=="-x" || a=="--language") language=args[i+1]; ++i; }
            continue;
        }
        if (!ended && a.size()>2 && a.compare(0,2,"-x")==0) {language=a.substr(2);continue;}
        if (!ended && a.compare(0,11,"--language=")==0) {language=a.substr(11);continue;}
        if (a.empty() || (!ended && a[0]=='-')) continue;
#ifdef _WIN32
        const auto slash=a.find_last_of("/\\");
#else
        const auto slash=a.find_last_of('/');
#endif
        const auto base=a.substr(slash==a.npos?0:slash+1);
        const auto dot=base.rfind('.');
        const auto ext=dot==base.npos?std::string():base.substr(dot);
        if (language!="c++" && language!="c++-cpp-output" &&
            ext!=".cpp" && ext!=".cc" && ext!=".cxx" && ext!=".C" && ext!=".cppm" &&
            ext!=".cxxm" && ext!=".ccm" && ext!=".ixx" && ext!=".ii") continue;
        const auto output=base.substr(0,dot)+".o";
        if (!outputs.insert(output).second && conflict.empty()) conflict=output;
    }
    return compile && modules ? conflict : std::string();
}
}
