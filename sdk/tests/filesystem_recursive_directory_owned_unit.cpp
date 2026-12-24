// SPDX-License-Identifier: Apache-2.0
#include "filesystem_extension_test.hpp"
int main(int argc,char** argv) {
    if(argc!=2)return 1;OwnedFilesystemRoot owned(argv[1]);if(!owned.create())return 2;
    auto sub=owned.root/"sub";if(!owned.directory(sub)||!owned.file(sub/"child")||!owned.file(owned.root/"top"))return 3;
    std::error_code ec;unsigned all=0,deep=0;
    for(fs::recursive_directory_iterator it(owned.root,ec),end;it!=end;it.increment(ec)) {
        if(ec)return 4;++all;if(it.depth()==1)++deep;
    }
    if(ec||all!=3||deep!=1)return 5;
    unsigned skipped=0;
    for(fs::recursive_directory_iterator it(owned.root,ec),end;it!=end;it.increment(ec)) {
        if(ec)return 6;if(it->is_directory(ec))it.disable_recursion_pending();++skipped;
    }
    if(ec||skipped!=2)return 7;
    fs::recursive_directory_iterator missing(owned.root/"missing",ec);
    if(!ec||missing!=fs::recursive_directory_iterator())return 8;
    return 0;
}
