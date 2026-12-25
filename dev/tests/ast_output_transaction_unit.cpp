// SPDX-License-Identifier: Apache-2.0
#include "driver/native_output_transaction.h"
#include <cassert>
#include <fstream>
#include <iterator>
static std::string read(const std::filesystem::path &path) {
    std::ifstream in(path); return {std::istreambuf_iterator<char>(in),{}};
}
int main(int argc,char**argv) {
    assert(argc==2);
    const std::filesystem::path root=argv[1], file=root/"tree.ast";
    {std::ofstream out(file);out<<"existing";}
    {
        driver::NativeOutputTransaction transaction(file.string());
        assert(transaction.open()); transaction.output()<<"uncommitted";
        assert(read(file)=="existing");
    }
    assert(read(file)=="existing");
    {
        driver::NativeOutputTransaction transaction(file.string());
        assert(transaction.open()); transaction.output()<<"complete";
        assert(transaction.commit());
    }
    assert(read(file)=="complete");
    for(const auto& entry:std::filesystem::directory_iterator(root))
        assert(entry.path().filename()=="tree.ast");
}
