// SPDX-License-Identifier: Apache-2.0
#include "filesystem_extension_test.hpp"
int main(int argc,char** argv) {
    if(argc!=2)return 1;OwnedFilesystemRoot owned(argv[1]);if(!owned.create()||!owned.file(owned.root/"data"))return 2;
    std::error_code ec;auto directory=fs::space(owned.root,ec);
    if(ec||!directory.capacity||directory.free>directory.capacity||directory.available>directory.free)return 3;
    auto file=fs::space(owned.root/"data",ec);if(ec||file.capacity!=directory.capacity)return 4;
    auto absent=fs::space(owned.root/"absent",ec);
    if(!ec||absent.capacity!=std::uintmax_t(-1)||absent.free!=std::uintmax_t(-1)||absent.available!=std::uintmax_t(-1))return 5;
    return 0;
}
