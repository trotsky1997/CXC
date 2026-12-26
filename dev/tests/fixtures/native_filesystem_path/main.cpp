// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <cstring>
namespace fs=std::filesystem;
static bool spell(const fs::path& path,const char* text){return path.native()==text;}
int main(){
    if(!fs::path().empty()||!spell(fs::path("/").parent_path(),"/")||
       !spell(fs::path("a/b/").parent_path(),"a/b")||!fs::path("a/b/").filename().empty())return 1;
    const fs::path p("//a///b.txt/");
    if(p.generic_string()!="/a/b.txt/"||p!=fs::path("/a/b.txt/")||
       p==fs::path("/a/b.txt")||!p.is_absolute()||!spell(p.relative_path(),"a///b.txt/"))return 2;
    if(!spell(fs::path("a/.profile").stem(),".profile")||!fs::path("a/.profile").extension().empty()||
       !spell(fs::path("a/tar.gz").stem(),"tar")||!spell(fs::path("a/tar.gz").extension(),".gz")||
       !spell(fs::path("file.").extension(),"."))return 3;
    fs::path joined("a");joined/=joined;
    if(!spell(joined,"a/a"))return 4;
    joined/="";if(!spell(joined,"a/a/"))return 5;
    joined/="/b";joined.replace_extension("txt");
    if(!spell(joined,"/b.txt")||!spell(joined.parent_path(),"/"))return 6;
    joined.replace_filename("z");joined+='!';if(!spell(joined,"/z!"))return 7;
    const char* input[]={"",".","a/..","a/b/../.","a//b/./c","/a/../../b","../a/..","a/..//b/","../../","/","//a///b"};
    const char* output[]={"",".",".","a/","a/b/c","/b","..","b/","../..","/","/a/b"};
    for(int i=0;i<11;++i)if(!spell(fs::path(input[i]).lexically_normal(),output[i]))return 8;
    if(!spell(fs::path("/a/b/c").lexically_relative("/a/d"),"../b/c")||
       !spell(fs::path("a/b/").lexically_relative("a"),"b/")||
       !spell(fs::path("a").lexically_relative("a"),".")||
       !fs::path("/a").lexically_relative("a").empty()||
       !fs::path("a").lexically_relative("../..").empty())return 9;
    auto it=p.begin();if(!spell(*it,"/"))return 10;
    ++it;if(!spell(*it,"a"))return 11;
    ++it;if(!spell(*it,"b.txt"))return 12;
    ++it;if(!it->empty())return 13;
    ++it;if(it!=p.end())return 14;
    --it;if(!it->empty())return 15;
    --it;if(!spell(*it,"b.txt"))return 16;
    --it;if(!spell(*it,"a"))return 17;
    --it;if(it!=p.begin())return 18;
    char raw[]={'x',char(0xff),'\0','z'};
    fs::path counted(std::string_view(raw,4));raw[0]='y';
    if(counted.native().size()!=4||counted.native()[0]!='x'||
       static_cast<unsigned char>(counted.native()[1])!=255||counted.native()[2]!=0)return 19;
    std::error_code ec;
    if(fs::status(counted,ec).type()!=fs::file_type::none||ec.value()!=CX_EINVAL)return 20;
    const fs::path original=fs::current_path(ec);
    if(ec||!original.is_absolute()||!fs::is_directory(original))return 21;
    if(!fs::is_regular_file("cx.toml",ec)||ec||fs::file_size("cx.toml",ec)!=8||ec)return 22;
    if(!fs::is_symlink("link.toml",ec)||ec||!fs::is_regular_file("link.toml")||
       fs::canonical("link.toml")!=original/"cx.toml")return 23;
    if(fs::status("dangling",ec).type()!=fs::file_type::not_found||!ec||
       fs::symlink_status("dangling",ec).type()!=fs::file_type::symlink||ec)return 24;
    if(fs::exists("missing",ec)||ec)return 25;
    if(!fs::canonical("missing",ec).empty()||ec.value()!=CX_ENOENT)return 26;
    if(fs::absolute("folder",ec)!=original/"folder"||ec)return 27;
    fs::current_path("folder",ec);if(ec||fs::current_path()!=original/"folder")return 28;
    fs::current_path("..",ec);if(ec||fs::current_path()!=original)return 29;
    fs::current_path("missing",ec);if(ec.value()!=CX_ENOENT||fs::current_path()!=original)return 30;
    if(fs::file_size("folder",ec)!=static_cast<std::uintmax_t>(-1)||ec.value()!=CX_EISDIR)return 31;
    try {fs::canonical("missing");return 32;}
    catch(const fs::filesystem_error& e){
        if(e.code().value()!=CX_ENOENT||e.path1()!=fs::path("missing")||!e.path2().empty()||
           std::string(e.what()).find("canonical")!=0)return 33;
        fs::filesystem_error copy(e);
        if(copy.path1()!=e.path1()||copy.what()!=e.what())return 34;
    }catch(...){return 35;}
    return 42;
}
