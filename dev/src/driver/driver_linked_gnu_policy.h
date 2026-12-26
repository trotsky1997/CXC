// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <vector>
#ifdef CXC_LINK_GNU
#include "../../cxc_platform.h"
#include "driver_sysroot_arguments.h"
#endif

namespace driver {
// This capability reflects actual link composition, never a path probe.
inline bool linked_gnu_available() noexcept
{
#ifdef CXC_LINK_GNU
    return true;
#else
    return false;
#endif
}

inline void require_linked_gnu(const std::string& engine,std::string& error)
{
    if(engine=="gcc"&&!linked_gnu_available())
        error="this CXC build has no linked GNU driver";
}

// The linked GNU driver locates its actual libexec/specs/libraries relative
// to argv[0]. An unlinked build must never look for a GNU executable, even
// when preparing an already-rejected request's diagnostic.
inline std::string choose_engine_path(const std::string& self,const std::string& engine)
{
#ifdef CXC_LINK_GNU
    if(engine=="native")return self;
    const size_t slash=self.find_last_of("/\\");
    const std::string dir=slash==std::string::npos?".":self.substr(0,slash);
#ifdef _WIN32
    const char* name="g++.exe";
#else
    const char* name="g++";
#endif
    const std::string nested=dir+"/../lib/cxc/gcc/bin/"+name;
    return cxc::executable(nested)?nested:dir+"/"+name;
#else
    (void)engine;
    return self;
#endif
}

inline void append_linked_gnu_sysroot(bool native,const std::string& engine,
        const std::vector<std::string>& rest,std::vector<std::string>& args,std::string& error)
{
#if defined(CXC_LINK_GNU) && defined(__linux__) && !defined(CXC_CROSS_MINGW)
    // The actual linked GNU distribution has its own relocated /usr.
    // Infer from its selected path, never PATH or the project.
    const std::string nested="/sdk/usr/lib/cx/lib/cxc/bin/g++";
    if(!native&&engine.size()>=nested.size()&&
       engine.compare(engine.size()-nested.size(),nested.size(),nested)==0)
    {
        const std::string root=engine.substr(0,engine.size()-nested.size())+"/sdk";
        if(!has_foreign_sysroot(rest))
        {
            if(access((root+"/usr/include/stdint.h").c_str(),R_OK)||
               access((root+"/usr/lib/Scrt1.o").c_str(),R_OK))
                error="incomplete CX application sysroot";
            args.push_back("--sysroot="+root);
        }
    }
#else
    (void)native;(void)engine;(void)rest;(void)args;(void)error;
#endif
}
}
