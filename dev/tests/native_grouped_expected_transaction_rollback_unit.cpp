// SPDX-License-Identifier: Apache-2.0
#include "driver/native_link_transaction.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>

namespace fs=std::filesystem;
static void put(const std::string& path,const std::string& value) {
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(value.data(),static_cast<std::streamsize>(value.size()));
    out.close();assert(out);
}
static std::string get(const std::string& path) {
    std::ifstream in(path,std::ios::binary);assert(in);
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
static struct stat identity(const std::string& path) {
    struct stat st{};assert(::lstat(path.c_str(),&st)==0&&S_ISREG(st.st_mode));return st;
}

int main(int argc,char** argv) {
    assert(argc==2);
    const fs::path dir=fs::canonical(argv[1]);
    assert(fs::is_directory(dir)&&fs::is_empty(dir));
    const std::array<std::string,3> paths={(dir/"combined.obj").string(),(dir/"safety.jsonl").string(),
                                          (dir/"ownership.json").string()};
    const std::array<std::string,3> prior={std::string("prior-object\0x",14),std::string("prior-safety\0y",14),
                                          std::string("prior-ownership\0z",17)};
    const std::array<std::string,3> next={"candidate-object","candidate-safety","candidate-ownership"};
    std::array<struct stat,3> identities{};
    for(unsigned i=0;i<paths.size();++i) {put(paths[i],prior[i]);identities[i]=identity(paths[i]);}
    std::array<std::string,3> stages{};
    {
        driver::NativeLinkTransactionFile object,safety,ownership;
        std::array<driver::NativeLinkTransactionFile*,3> files={&object,&safety,&ownership};
        std::string error;
        for(unsigned i=0;i<files.size();++i) {
            assert(files[i]->prepare(paths[i],error));
            stages[i]=files[i]->stage();
            const fs::path stage=stages[i];
            assert(stage.filename()=="new"&&stage.parent_path().parent_path()==dir&&
                   stage.parent_path().filename().string().starts_with(".cxc-link-"));
            const auto backup=identity((stage.parent_path()/"previous").string());
            assert(backup.st_dev==identities[i].st_dev&&backup.st_ino==identities[i].st_ino);
            put(stages[i],next[i]);assert(get(stages[i])==next[i]);
            std::printf("stage%u=%s\n",i,stages[i].c_str());
        }
        assert(object.publish(error)&&safety.publish(error));
        assert(get(paths[0])==next[0]&&get(paths[1])==next[1]&&get(paths[2])==prior[2]);
        // Deterministic obstruction only in the owned third stage. The
        // previous destination remains intact, so publish reaches rename.
        assert(std::remove(stages[2].c_str())==0);
        assert(!ownership.publish(error)&&error=="cannot publish native link output: "+paths[2]);
        assert(get(paths[2])==prior[2]);
        std::printf("failure=%s\n",error.c_str());
        // No commit: production destructors restore installed prior files.
    }
    for(unsigned i=0;i<paths.size();++i) {
        const auto st=identity(paths[i]);
        assert(st.st_dev==identities[i].st_dev&&st.st_ino==identities[i].st_ino&&
               st.st_size==identities[i].st_size&&get(paths[i])==prior[i]);
        assert(!fs::exists(fs::path(stages[i]).parent_path()));
        std::printf("restored%u=%ju:%ju:%ju\n",i,static_cast<std::uintmax_t>(st.st_dev),
                    static_cast<std::uintmax_t>(st.st_ino),static_cast<std::uintmax_t>(st.st_size));
    }
    assert(std::distance(fs::directory_iterator(dir),fs::directory_iterator{})==3);
    std::puts("ACTUAL_GROUPED_OUTPUT_ROLLBACK_PASS");return 42;
}
