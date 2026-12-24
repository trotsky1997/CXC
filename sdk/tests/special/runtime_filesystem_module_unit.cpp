// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main(int argc,char** argv){
    if(argc!=2)return 1;
    namespace fs=std::filesystem;
    fs::path base=fs::absolute(argv[1]);std::error_code code;
    runtime_unit::expect(fs::create_directory(base,code)&&!code);
    const auto file=base/"module.txt";
    {std::ofstream output(file);output<<"module "<<42;output.close();runtime_unit::expect(!output.fail());}
    runtime_unit::expect(fs::file_size(file,code)==9&&!code);
    runtime_unit::expect(fs::is_regular_file(fs::status(file)));
    unsigned entries=0;for(const fs::directory_entry& entry:fs::directory_iterator(base)){runtime_unit::expect(entry.path()==file&&entry.is_regular_file());++entries;}
    runtime_unit::expect(entries==1&&!fs::is_empty(base));
    runtime_unit::expect(fs::path("a/b/..").lexically_normal().generic_string()=="a/");
    auto options=fs::copy_options::overwrite_existing|fs::copy_options::skip_existing;
    runtime_unit::expect((options&fs::copy_options::skip_existing)!=fs::copy_options::none);
    runtime_unit::expect(fs::remove(file,code)&&!code&&fs::remove(base,code)&&!code);
    return runtime_unit::finish();
}
