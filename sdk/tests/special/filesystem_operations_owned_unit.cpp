// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <fstream>
#include <cx/filesystem_native.hpp>
#include "runtime_ieee_test.hpp"
namespace fs=std::filesystem;
int main(int argc,char** argv){
    if(argc!=2)return 1;
    const fs::path base=fs::absolute(argv[1]);
    std::error_code code;
    runtime_unit::expect(fs::create_directories(base/"first"/"nested",code)&&!code);
    runtime_unit::expect(!fs::create_directories(base/"first"/"nested",code)&&!code);
    runtime_unit::expect(fs::is_directory(base)&&fs::exists(base/"first"));
    const auto source=base/u8"first/雪.bin";
    const char bytes[]{'a','\0','b','\n','z'};
    {std::ofstream file(source,std::ios::binary);file.write(bytes,sizeof(bytes));file.close();runtime_unit::expect(!file.fail());}
    runtime_unit::expect(fs::is_regular_file(source)&&fs::file_size(source)==sizeof(bytes));
    runtime_unit::expect(fs::hard_link_count(source)>=1&&fs::equivalent(source,source,code)&&!code);
    const auto copied=base/"copied.bin";
    runtime_unit::expect(fs::copy_file(source,copied,code)&&!code&&fs::file_size(copied)==sizeof(bytes));
    runtime_unit::expect(!fs::copy_file(source,copied,fs::copy_options::skip_existing,code)&&!code);
    runtime_unit::expect(!fs::copy_file(source,copied,code)&&code==std::errc::file_exists);
    runtime_unit::expect(!fs::copy_file(source,source,fs::copy_options::overwrite_existing,code)&&code);
    runtime_unit::expect(fs::file_size(source)==sizeof(bytes));
    runtime_unit::expect(!fs::copy_file(source,copied,fs::copy_options::skip_existing|fs::copy_options::overwrite_existing,code)&&code==std::errc::invalid_argument);
    runtime_unit::expect(!fs::copy_file(source,copied,fs::copy_options::update_existing,code)&&!code);
    fs::resize_file(copied,2,code);runtime_unit::expect(!code&&fs::file_size(copied)==2);
    runtime_unit::expect(fs::copy_file(source,copied,fs::copy_options::overwrite_existing,code)&&!code);
    {std::ifstream file(copied,std::ios::binary);char output[sizeof(bytes)]{};file.read(output,sizeof(output));runtime_unit::expect(file.gcount()==sizeof(bytes));for(unsigned i=0;i<sizeof(bytes);++i)runtime_unit::expect(output[i]==bytes[i]);}
    const auto renamed=base/"renamed.bin";fs::rename(copied,renamed,code);
    runtime_unit::expect(!code&&!fs::exists(copied)&&fs::exists(renamed));
    fs::resize_file(renamed,8,code);runtime_unit::expect(!code&&fs::file_size(renamed)==8);
    {std::ifstream file(renamed,std::ios::binary);file.seekg(5);char zeros[3]{1,1,1};file.read(zeros,3);runtime_unit::expect(zeros[0]==0&&zeros[1]==0&&zeros[2]==0);}
    const auto missing=base/"missing";
    auto missing_status=fs::status(missing,code);runtime_unit::expect(missing_status.type()==fs::file_type::not_found&&code==std::errc::no_such_file_or_directory);
    runtime_unit::expect(!fs::exists(missing,code)&&!code);
    runtime_unit::expect(fs::status(missing).type()==fs::file_type::not_found);
    runtime_unit::expect(fs::file_size(missing,code)==std::uintmax_t(-1)&&code);
#if defined(__cpp_exceptions)
    bool caught=false;
    try {(void)fs::file_size(missing);}catch(const fs::filesystem_error& error){caught=error.path1()==missing&&error.code()==std::errc::no_such_file_or_directory;}
    runtime_unit::expect(caught);
#endif
    runtime_unit::expect(fs::file_size(base,code)==std::uintmax_t(-1)&&code==std::errc::is_a_directory);
    runtime_unit::expect(!fs::remove(base,code)&&code==std::errc::directory_not_empty);
    const auto original=fs::current_path(code);runtime_unit::expect(!code&&original.is_absolute());
    fs::current_path(base,code);runtime_unit::expect(!code&&fs::equivalent(fs::current_path(),base));
    runtime_unit::expect(fs::absolute("first").lexically_normal()==(base/"first").lexically_normal());
    fs::current_path(original,code);runtime_unit::expect(!code);
    std::string nul_text("invalid\0suffix",14);fs::path invalid(nul_text);
    runtime_unit::expect(!fs::exists(invalid,code)&&code==std::errc::invalid_argument);
    runtime_unit::expect(fs::remove(source,code)&&!code);
    runtime_unit::expect(fs::remove(renamed,code)&&!code);
    runtime_unit::expect(!fs::remove(missing,code)&&!code);
    runtime_unit::expect(fs::remove(base/"first"/"nested",code)&&!code);
    runtime_unit::expect(fs::remove(base/"first",code)&&!code);
    runtime_unit::expect(fs::remove(base,code)&&!code);
    return runtime_unit::finish();
}
