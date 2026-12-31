// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <cstdio>
#include <initializer_list>

namespace fs = std::filesystem;
using Opt = fs::copy_options;
using Walk = fs::recursive_directory_iterator;
using Dir = fs::directory_options;

static int lexical() {
    std::error_code ec;
    for (const char* p : {"missing","file","file/not","loop","dir","dangle","dir/","dir/..",
                          "dir/sub/","dir/sub//","dir/sub/../",""})
        for (const char* q : {"file","dir","loop","missing","file/not","dir/sub",""}) {
            bool same=fs::equivalent(p,q,ec);
            std::printf("%s %s : eq=%d/%d",p,q,int(same),ec.value());
            auto r=fs::relative(p,q,ec);
            std::printf(" rel=%s/%d lex=%s\n",r.c_str(),ec.value(),fs::path(p).lexically_relative(q).c_str());
        }
    if (!fs::equivalent("file","hard") || !fs::equivalent("file","ref")) return 1;
    if (fs::equivalent("dir","file",ec) || ec) return 2;
    return 0;
}

static int traversal() {
    std::error_code ec;
    int dirs=0, files=0, links=0;
    for (Walk it("tree",ec), end; it!=end; it.increment(ec)) {
        if (ec || it.depth()<0 || it.depth()>2 || !it.recursion_pending()) return 3;
        if (it->is_symlink()) ++links;
        else if (it->is_directory()) ++dirs;
        else if (it->is_regular_file()) ++files;
        else return 4;
        if (it->path().filename()=="prune") {
            it.disable_recursion_pending();
            if (it.recursion_pending()) return 5;
        }
    }
    if (ec || dirs!=3 || files!=2 || links!=2) return 6;
    int visited=0;
    for (const auto& entry : Walk("tree",Dir::follow_directory_symlink)) {
        if (entry.path().filename()=="guard") ++visited;
    }
    if (visited!=1) return 7;
    Walk pop("single");
    if (pop.depth()!=0) return 8;
    ++pop;
    if (pop.depth()!=1) return 9;
    pop.pop(ec);
    if (ec || pop!=Walk()) return 10;
    Walk absent("missing",ec);
    if (!ec || absent!=Walk()) return 11;
    Walk empty("empty",ec);
    if (ec || empty!=Walk()) return 12;
    Walk denied("denied",ec);
    if (ec.value()!=13 || denied!=Walk()) return 13;
    Walk skip("denied",Dir::skip_permission_denied,ec);
    if (ec || skip!=Walk()) return 14;
    return 0;
}

static int copying() {
    std::error_code ec;
    if (!fs::copy_file("file","new",ec) || ec) return 15;
    if (fs::copy_file("file","new",ec) || ec.value()!=17) return 16;
    if (fs::copy_file("file","skip",Opt::skip_existing,ec) || ec) return 17;
    if (!fs::copy_file("file","existing",Opt::overwrite_existing,ec) || ec) return 18;
    if (!fs::copy_file("file","older",Opt::update_existing,ec) || ec) return 19;
    if (fs::copy_file("file","newer",Opt::update_existing,ec) || ec) return 20;
    for (const char* alias : {"file","hard","ref"})
        if (fs::copy_file("file",alias,Opt::overwrite_existing,ec) || ec.value()!=17) return 21;
    for (const char* wrong : {"dir","fifo"}) {
        if (fs::copy_file("file",wrong,Opt::overwrite_existing,ec) || ec.value()!=22) return 22;
        if (fs::copy_file(wrong,"output",ec) || ec.value()!=22) return 23;
    }
    if (fs::copy_file("missing","output",ec) || ec.value()!=2) return 24;
    if (fs::copy_file("loop","output",ec) || ec.value()!=40) return 25;
    try { fs::copy_file("file","hard"); return 26; }
    catch (const fs::filesystem_error& e) {
        if (e.code().value()!=17 || e.path1()!="file" || e.path2()!="hard") return 27;
    }
    return 0;
}

static int mutations() {
    std::error_code ec;
    if (fs::create_directories("",ec) || ec.value()!=22) return 28;
    if (fs::create_directories("file/sub",ec) || ec.value()!=20) return 29;
    if (!fs::create_directories("new-dir/sub/.",ec) || ec) return 30;
    if (fs::create_directories("new-dir/sub")) return 31;
    if (fs::create_directory("new-dir/sub",ec) || ec) return 32;
    if (fs::create_directory("file",ec) || ec.value()!=17) return 33;
    fs::rename("missing","untouched",ec);
    if (ec.value()!=2) return 34;
    fs::rename("new","renamed");
    if (fs::exists("new") || !fs::is_regular_file("renamed")) return 35;
    if (fs::remove("file/sub",ec) || ec.value()!=20) return 36;
    if (fs::remove("missing",ec) || ec) return 37;
    if (fs::remove("tree",ec) || !ec) return 38;
    if (fs::remove_all("missing",ec)!=0 || ec) return 39;
    if (fs::remove_all("file/sub",ec)!=std::uintmax_t(-1) || ec.value()!=20) return 40;
    if (fs::remove_all("tree",ec)!=9 || ec || !fs::exists("outside/guard")) return 41;
    if (fs::remove_all("new-dir")!=2 || fs::exists("new-dir")) return 43;
    if (!fs::remove("dangle")) return 44;
#if !__STDC_HOSTED__
    // A trailing separator must not turn a directory symlink into a request
    // to unlink its target's children. Test this stricter guarantee separately.
    if (fs::remove_all("dir-link/",ec)!=std::uintmax_t(-1) || ec.value()!=20) return 45;
    if (!fs::is_regular_file("outside/guard")) return 46;
    const fs::path embedded(std::string("file\0hidden",11));
    if (fs::remove(embedded,ec) || ec.value()!=22 || !fs::exists("file")) return 47;
#endif
    if (fs::remove_all("dir-link")!=1 || !fs::exists("outside/guard")) return 48;
    return 0;
}

int main(int argc,char** argv) {
    if (argc!=2) return 99;
    fs::current_path(argv[1]);
    if (int code=lexical()) return code;
    if (int code=traversal()) return code;
    if (int code=copying()) return code;
    if (int code=mutations()) return code;
    return 42;
}
