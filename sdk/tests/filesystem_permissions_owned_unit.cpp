// SPDX-License-Identifier: Apache-2.0
#include "filesystem_extension_test.hpp"
int main(int argc,char** argv) {
    if(argc!=2)return 1;OwnedFilesystemRoot owned(argv[1]);if(!owned.create()||!owned.file(owned.root/"data"))return 2;
    auto file=owned.root/"data";std::error_code ec;
#ifdef _WIN64
    fs::permissions(file,fs::perms::owner_write,fs::perm_options::remove,ec);if(ec)return 3;
    if((fs::status(file,ec).permissions()&fs::perms(0222))!=fs::perms::none||ec)return 4;
    fs::permissions(file,fs::perms::owner_write,fs::perm_options::add,ec);if(ec)return 5;
#else
    fs::permissions(file,fs::perms::owner_all,ec);if(ec)return 3;
    if((fs::status(file,ec).permissions()&fs::perms::mask)!=fs::perms::owner_all||ec)return 4;
    fs::permissions(file,fs::perms::group_read,fs::perm_options::add,ec);if(ec)return 5;
    fs::permissions(file,fs::perms::owner_exec,fs::perm_options::remove,ec);if(ec)return 6;
    auto mode=fs::status(file,ec).permissions();
    if(ec||(mode&fs::perms::group_read)==fs::perms::none||(mode&fs::perms::owner_exec)!=fs::perms::none)return 7;
#endif
    fs::permissions(file,fs::perms::none,fs::perm_options(0),ec);
    if(!ec||ec.value()!=CX_EINVAL)return 8;
    return 0;
}
