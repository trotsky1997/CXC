// SPDX-License-Identifier: Apache-2.0
#include "preprocess/source/tu_dependency_facts.h"
#include <cassert>
#include <iostream>
#include <sstream>
#include <string>
int main() {
    NativeTuDependencyFacts observed;
    observed.source="/work/main.cpp";observed.object="/work/main.o";observed.object_bytes=128;observed.edition=23;
    // Same actual content identity held once for two observed path aliases.
    observed.content(1,2,"header\n");
    observed.input("/work/a.hpp",1,2);
    observed.input("/work/alias.hpp",1,2);
    observed.probe("/work/a.hpp",true);
    observed.probe("/work/absent.hpp",false);
    observed.probe("/work/absent.hpp",false);
    assert(observed.cacheable()&&observed.probe_attempts==3&&observed.input_bytes==7);
    std::ostringstream text;assert(observed.write(text));
    assert(text.str().find("\"inputIdentities\":1")!=std::string::npos);
    assert(text.str().find("/work/alias.hpp")!=std::string::npos);
    assert(text.str().find("\"opened\":false")!=std::string::npos);
    NativeTuDependencyFacts resource;
    resource.source=observed.source;resource.object=observed.object;resource.object_bytes=128;
    resource.resource_embed=true;
    resource.content(4,5,"data");
    resource.input("/work/data.bin",4,5,true);
    resource.probe("/work/data.bin",true);
    assert(resource.cacheable());
    resource.content(4,5,"data");
    assert(resource.cacheable()&&resource.input_bytes==4);
    resource.content(4,5,"edit");
    assert(!resource.complete&&!resource.cacheable());
    // Contradictory actual path/probe observation cannot authorize reuse.
    observed.probe("/work/absent.hpp",true);
    assert(!observed.complete&&!observed.cacheable());
    NativeTuDependencyFacts volatile_input;
    volatile_input.content(1,3,"x");volatile_input.input("/work/time.cpp",1,3);
    volatile_input.volatile_time=true;
    assert(volatile_input.complete&&!volatile_input.cacheable());
    NativeTuDependencyFacts unknown;
    unknown.input("/work/unknown.hpp",1,9);
    assert(!unknown.complete&&!unknown.cacheable());
    NativeTuDependencyFacts large;
    large.content(1,4,std::string(16*1024*1024+1,'x'));
    assert(!large.complete&&large.input_bytes==0);
    NativeTuDependencyFacts probes;
    for(unsigned i=0;i<4097;++i)probes.probe("/work/p"+std::to_string(i),false);
    assert(!probes.complete&&!probes.cacheable());
    std::cout<<"CX_S26_NATIVE_TU_DEPENDENCY_FACTS_UNIT_PASS 9\n";
}
