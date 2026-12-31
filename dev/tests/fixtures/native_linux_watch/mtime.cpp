// SPDX-License-Identifier: Apache-2.0
#include <cerrno>
#include <filesystem>
#include <chrono>

namespace fs=std::filesystem;
int main(){
    std::error_code ec;
    if(fs::last_write_time("absent",ec)!=fs::file_time_type::min() || ec.value()!=ENOENT)return 11;
    try {(void)fs::last_write_time("absent");return 12;}
    catch(const fs::filesystem_error& ex){if(ex.code().value()!=ENOENT)return 13;}
    const auto newest=fs::last_write_time("newest",ec);
    if(ec || newest.time_since_epoch().count()!=-4737663999876543211L)return 14;
    if(fs::last_write_time("newest-link")!=newest)return 15;
    if((newest-fs::last_write_time("prior")).count()!=1)return 16;
    if(fs::last_write_time("before").time_since_epoch().count()!=-6437664000000000001L)return 17;
    if(fs::last_write_time("zero").time_since_epoch().count()!=-6437664000000000000L)return 18;
    if(fs::last_write_time("cycle",ec)!=fs::file_time_type::min() || ec.value()!=ELOOP)return 19;
    if(fs::file_time_type::clock::now()<=newest)return 20;
    return 42;
}
