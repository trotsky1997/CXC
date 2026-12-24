// SPDX-License-Identifier: Apache-2.0
#include "filesystem_extension_test.hpp"
#include <chrono>
int main(int argc,char** argv) {
    if(argc!=2)return 1;OwnedFilesystemRoot owned(argv[1]);if(!owned.create()||!owned.file(owned.root/"data"))return 2;
    auto file=owned.root/"data";std::error_code ec;
    auto original=fs::last_write_time(file,ec);if(ec)return 3;
    auto wanted=original-std::chrono::seconds(3);
    fs::last_write_time(file,wanted,ec);if(ec)return 4;
    auto read=fs::last_write_time(file,ec);if(ec||read!=wanted)return 5;
    auto native=cx::filesystem::last_write_timestamp(file,ec);if(ec||!native.is_valid())return 6;
    cx_fs_timestamp invalid{native.seconds,1000000000};
    if(cx_fs_set_modified_time(file.c_str(),file.native().size(),true,&invalid)!=CX_EINVAL)return 7;
    auto absent=fs::last_write_time(owned.root/"absent",ec);if(!ec||absent!=fs::file_time_type::min())return 8;
    return 0;
}
