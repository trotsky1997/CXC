// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <type_traits>
#include <vector>
#include "runtime_ieee_test.hpp"
namespace fs=std::filesystem;
static_assert(std::bidirectional_iterator<fs::path::iterator>);
#if defined(_WIN64)
static_assert(std::is_same_v<fs::path::value_type,wchar_t>);
#else
static_assert(std::is_same_v<fs::path::value_type,char>);
#endif
int main(){
    runtime_unit::expect(fs::path().empty());
    fs::path text("folder/sub/file.tar.gz");
    runtime_unit::expect(text.filename()=="file.tar.gz"&&text.stem()=="file.tar"&&text.extension()==".gz");
    runtime_unit::expect(text.parent_path()=="folder/sub"&&text.is_relative()&&text.has_filename());
    runtime_unit::expect(fs::path(".config").extension().empty());
    runtime_unit::expect(fs::path("..").stem()==".."&&fs::path("..").extension().empty());
    runtime_unit::expect(fs::path("name.").extension()==".");
    runtime_unit::expect(fs::path("a///b")==fs::path("a/b"));
    runtime_unit::expect(fs::path("a/")!=fs::path("a"));
    runtime_unit::expect((fs::path("a")/"b").generic_string()=="a/b");
    runtime_unit::expect((fs::path("a")/fs::path()).generic_string()=="a/");
    text.replace_extension("txt");runtime_unit::expect(text.filename()=="file.tar.txt");
    text.replace_filename("next");runtime_unit::expect(text.generic_string()=="folder/sub/next");
    text.remove_filename();runtime_unit::expect(text.generic_string()=="folder/sub/");
    text.clear();runtime_unit::expect(text.empty());
    runtime_unit::expect(fs::path("a/b/../").lexically_normal().generic_string()=="a/");
    runtime_unit::expect(fs::path("a/..").lexically_normal()==".");
    runtime_unit::expect(fs::path("a/../../b").lexically_normal().generic_string()=="../b");
    runtime_unit::expect(fs::path("a/b/c").lexically_relative("a/d").generic_string()=="../b/c");
    runtime_unit::expect(fs::path("a").lexically_relative("a")==".");
    fs::path parts("alpha//beta/");std::vector<fs::path> components(parts.begin(),parts.end());
    runtime_unit::expect(components.size()==3&&components[0]=="alpha"&&components[1]=="beta"&&components[2].empty());
    auto last=parts.end();--last;runtime_unit::expect(last->empty());--last;runtime_unit::expect(*last=="beta");
    fs::path unicode(u8"雪/😀.txt");
    runtime_unit::expect(unicode.u8string()==std::u8string(u8"雪/😀.txt"));
    runtime_unit::expect(unicode.u16string()==std::u16string(u"雪/😀.txt"));
    runtime_unit::expect(fs::path(unicode.u32string())==unicode);
    auto copied=unicode;auto moved=std::move(copied);runtime_unit::expect(moved==unicode);
    const char range[]{'a','/','b'};runtime_unit::expect(fs::path(range,range+3).generic_string()=="a/b");
#if defined(_WIN64)
    runtime_unit::expect(fs::path(L"C:\\a\\b").root_name()==L"C:");
    runtime_unit::expect(fs::path(L"C:\\a\\b").root_directory()==L"\\");
    runtime_unit::expect(fs::path(L"C:\\a\\b").is_absolute());
    runtime_unit::expect(fs::path(L"C:relative").is_relative());
    runtime_unit::expect((fs::path(L"C:")/L"relative").native()==L"C:relative");
    runtime_unit::expect(fs::path(L"\\\\server\\share\\a").root_name()==L"\\\\server");
    runtime_unit::expect(fs::path(L"C:/a").make_preferred().native()==L"C:\\a");
#else
    runtime_unit::expect(fs::path("/a/b").root_path()=="/"&&fs::path("/a/b").is_absolute());
    runtime_unit::expect(fs::path("/../../a").lexically_normal()=="/a");
    runtime_unit::expect((fs::path("a")/"/b")=="/b");
    runtime_unit::expect(fs::path("C:relative").root_name().empty());
#endif
    return runtime_unit::finish();
}
