// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <filesystem>
#include <cstdio>
#include <vector>
#include <cx/errno.hpp>
namespace fs=std::filesystem;
struct OwnedFilesystemRoot {
    fs::path root;std::vector<fs::path> paths;
    explicit OwnedFilesystemRoot(const char* value):root(value){}
    bool create() {std::error_code ec;if(!fs::create_directory(root,ec)||ec)return false;paths.push_back(root);return true;}
    bool directory(const fs::path& p) {std::error_code ec;if(!fs::create_directory(p,ec)||ec)return false;paths.push_back(p);return true;}
    bool file(const fs::path& p) {
        auto name=p.string();auto* stream=std::fopen(name.c_str(),"wbx");if(!stream)return false;
        paths.push_back(p);const bool ok=std::fwrite("data",1,4,stream)==4;return std::fclose(stream)==0&&ok;
    }
    ~OwnedFilesystemRoot(){std::error_code ec;for(auto i=paths.rbegin();i!=paths.rend();++i)fs::remove(*i,ec);}
};
