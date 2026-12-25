// SPDX-License-Identifier: Apache-2.0
#include "preprocess/preprocessor.h"
#include <cassert>
#include <sstream>
#include <string>
int main(int argc,char** argv) {
    assert(argc==2);
    const std::string root=argv[1];
    PreprocessorOptions options;options.hosted=true;options.cxx_edition=23;
    std::istringstream input("#line 40 \"decoy/virtual.cpp\"\n#define HEADER \"chosen.h\"\n#include HEADER\n");
    Preprocessor pp(options,root+"/physical/main.cpp",&input);
    while(pp.next().kind!=PPTokenKind::EndOfFile){}
    const auto paths=pp.dependency_headers(true);
    assert(paths.size()==1 && paths[0]==root+"/physical/chosen.h");
}
