#include "driver/module_batch_outputs.h"
#include <cassert>
int main() {
    using driver::module_batch_conflict;
    assert(module_batch_conflict({"-fmodules","-c","src/M.cpp","other/M.cppm"})=="M.o");
    assert(module_batch_conflict({"-fmodules","-c","-x","c++","a/mod","b/mod"})=="mod.o");
    assert(module_batch_conflict({"-fmodules","-c","-I","other/M.cpp","src/M.cpp"}).empty());
    assert(module_batch_conflict({"-fmodules","-c","api.cpp","impl.cpp","use.cpp"}).empty());
    assert(module_batch_conflict({"-c","a/a.cpp","b/a.cpp"}).empty());
    assert(module_batch_conflict({"-fmodules","-fno-modules","-c","a/a.cpp","b/a.cpp"}).empty());
}
