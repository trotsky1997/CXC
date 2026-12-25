// SPDX-License-Identifier: Apache-2.0
#include "preprocess/preprocessor.h"
#include <algorithm>
#include <cassert>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    assert(argc == 2);
    PreprocessorOptions options;
    options.cxx_edition=23;
    options.hosted=true;
    options.include_paths.push_back(argv[1]);
    std::istringstream input(
        "#if !__has_include(<existing.h>) || __has_include(<absent.h>)\n#error bad probe\n#endif\n"
        "#if !__has_include(<existing.h>)\n#error bad repeated probe\n#endif\n");
    Preprocessor pp(options,"unit.cpp",&input);
    while (pp.next().kind!=PPTokenKind::EndOfFile) {}
    const auto deps=pp.dependency_headers(true);
    assert(deps.size()==1 && deps.front()==std::string(argv[1])+"/existing.h");
    assert(pp.dependency_headers(false)==deps);
    std::ostringstream included;
    pp.trace_includes(included);
    assert(included.str().find("existing.h")==std::string::npos);
}
