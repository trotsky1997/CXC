// SPDX-License-Identifier: Apache-2.0
#include "preprocess/preprocessor.h"
#include <cassert>
#include <sstream>
#include <string>
int main(int argc,char** argv) {
    assert(argc==2);
    const std::string root=argv[1];
    PreprocessorOptions options; options.hosted=true; options.cxx_edition=23;
    std::istringstream input("#define H \"literal\\n.h\"\n#if !__has_include(H)\n#error unavailable\n#endif\n#include H\n");
    Preprocessor pp(options,root+"/user.cpp",&input);
    while(pp.next().kind!=PPTokenKind::EndOfFile){}
    const auto deps=pp.dependency_headers(true);
    assert(deps.size()==1 && deps[0]==root+"/literal\\n.h");
}
