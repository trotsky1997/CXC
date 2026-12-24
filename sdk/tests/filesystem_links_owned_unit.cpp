// SPDX-License-Identifier: Apache-2.0
#include "filesystem_extension_test.hpp"
int main(int argc,char** argv) {
    if(argc!=2)return 1;OwnedFilesystemRoot owned(argv[1]);if(!owned.create()||!owned.file(owned.root/"data"))return 2;
    std::error_code ec;auto hard=owned.root/"hard";
    fs::create_hard_link(owned.root/"data",hard,ec);if(ec)return 3;owned.paths.push_back(hard);
    if(!fs::equivalent(hard,owned.root/"data",ec)||ec)return 4;
    auto symbolic=owned.root/"symbolic";fs::create_symlink("data",symbolic,ec);
#ifdef _WIN64
    if(ec&&ec.value()==CX_EACCES){ec.clear();return 0;}
#endif
    if(ec)return 5;owned.paths.push_back(symbolic);
    if(fs::read_symlink(symbolic,ec)!=fs::path("data")||ec)return 6;
    if(fs::canonical(symbolic,ec)!=fs::canonical(owned.root/"data")||ec)return 7;
    if(!fs::read_symlink(owned.root/"data",ec).empty()||!ec)return 8;
    return 0;
}
