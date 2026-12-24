// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <fstream>
#include <vector>
#include <algorithm>
#include <cx/filesystem_native.hpp>
#include "runtime_ieee_test.hpp"
namespace fs=std::filesystem;
static_assert(std::input_iterator<fs::directory_iterator>);
static_assert(!std::forward_iterator<fs::directory_iterator>);
static_assert(std::ranges::borrowed_range<fs::directory_iterator>);
int main(int argc,char** argv){
    if(argc!=2)return 1;
    const auto base=fs::absolute(argv[1]);std::error_code code;
    runtime_unit::expect(fs::create_directories(base/"empty",code)&&!code);
    runtime_unit::expect(fs::is_empty(base/"empty",code)&&!code);
    {std::ofstream file(base/"plain.txt");file<<"plain";}
    {std::ofstream file(base/u8"雪.txt");file<<"unicode";}
    {std::ofstream file(base/"zero.txt");}
    runtime_unit::expect(fs::is_empty(base/"zero.txt",code)&&!code);
    runtime_unit::expect(!fs::is_empty(base/"plain.txt",code)&&!code);
    runtime_unit::expect(!fs::is_empty(base,code)&&!code);
    {
        fs::directory_iterator end;
        runtime_unit::expect(end==fs::directory_iterator());
        fs::directory_iterator first(base,code);runtime_unit::expect(!code&&first!=end);
        const auto original=first->path();auto old=first++;
        runtime_unit::expect(old->path()==original&&first!=end&&first->path()!=original);
        auto alias=first;++alias;
        runtime_unit::expect(alias==first&&alias->path()==first->path());
        auto moved=std::move(alias);runtime_unit::expect(alias==end&&moved==first);
        while(moved!=end)moved.increment(code);
        runtime_unit::expect(!code&&first==end);
    }
    {
        std::vector<std::string> names;
        for(const auto& entry:fs::directory_iterator(base)){
            runtime_unit::expect(entry.path().parent_path()==base);
            runtime_unit::expect(entry.path().filename()!="."&&entry.path().filename()!="..");
            if(entry.path().filename()=="empty")runtime_unit::expect(entry.is_directory());
            else runtime_unit::expect(entry.is_regular_file());
            names.push_back(entry.path().filename().string());
        }
        std::sort(names.begin(),names.end());
        runtime_unit::expect(names.size()==4);
        runtime_unit::expect(std::count(names.begin(),names.end(),std::string("empty"))==1);
        runtime_unit::expect(std::count(names.begin(),names.end(),std::string("plain.txt"))==1);
        runtime_unit::expect(std::count(names.begin(),names.end(),std::string("zero.txt"))==1);
        runtime_unit::expect(std::count(names.begin(),names.end(),fs::path(u8"雪.txt").string())==1);
    }
    {
        cx_fs_directory* raw=nullptr;
        runtime_unit::expect(cx_fs_directory_open(base.c_str(),base.native().size(),&raw)==0&&raw);
        unsigned entries=0;
        for(;;){cx_fs_char* name=nullptr;std::size_t size=0;int type=0;
            auto error=cx_fs_directory_next(raw,&name,&size,&type);runtime_unit::expect(error==0);
            if(error||!name)break;
            runtime_unit::expect(size>0&&name[size]==0);++entries;cx_fs_free(name);
        }
        cx_fs_directory_close(raw);runtime_unit::expect(entries==4);
    }
    {
        fs::directory_iterator empty(base/"empty",code);runtime_unit::expect(!code&&empty==fs::directory_iterator());
        fs::directory_iterator missing(base/"missing",code);runtime_unit::expect(code==std::errc::no_such_file_or_directory&&missing==fs::directory_iterator());
        fs::directory_iterator regular(base/"plain.txt",code);runtime_unit::expect(code==std::errc::not_a_directory&&regular==fs::directory_iterator());
        fs::directory_iterator invalid(base,static_cast<fs::directory_options>(8),code);runtime_unit::expect(code==std::errc::invalid_argument&&invalid==fs::directory_iterator());
    }
    {
        const auto file=base/"cached.bin";{std::ofstream output(file);output<<"cache";}
        fs::directory_entry entry(file,code);runtime_unit::expect(!code&&entry.exists()&&entry.file_size()==5);
        auto copy=entry;fs::remove(file,code);runtime_unit::expect(!code);
        entry.refresh(code);runtime_unit::expect(code==std::errc::no_such_file_or_directory);
        runtime_unit::expect(!entry.exists(code)&&!code);
        runtime_unit::expect(copy.path()==file);
        entry.assign(base/"plain.txt",code);runtime_unit::expect(!code&&entry.is_regular_file());
        entry.replace_filename("zero.txt",code);runtime_unit::expect(!code&&entry.file_size()==0);
    }
    runtime_unit::expect(fs::remove(base/"plain.txt",code)&&!code);
    runtime_unit::expect(fs::remove(base/u8"雪.txt",code)&&!code);
    runtime_unit::expect(fs::remove(base/"zero.txt",code)&&!code);
    runtime_unit::expect(fs::remove(base/"empty",code)&&!code);
    runtime_unit::expect(fs::is_empty(base,code)&&!code);
    runtime_unit::expect(fs::remove(base,code)&&!code);
    return runtime_unit::finish();
}
