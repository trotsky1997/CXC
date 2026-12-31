// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using O = fs::copy_options;

int main(int argc,char** argv) {
    if (argc!=2) return 99;
    fs::current_path(argv[1]);
    std::error_code ec;
    fs::copy("source","skip",O::recursive | O::skip_symlinks,ec);
    if (ec || !fs::is_regular_file("skip/sub/deep/file")) return 1;
    if (fs::is_symlink("skip/alias") || fs::exists("skip/alias") || fs::is_symlink("skip/broken")) return 2;
    fs::copy("source","kept",O::recursive | O::copy_symlinks);
    if (!fs::is_symlink("kept/alias") || !fs::is_symlink("kept/broken")) return 3;
    if (fs::read_symlink("kept/alias")!="sub/deep/file" || fs::read_symlink("kept/broken")!="no-file") return 4;
    if (fs::equivalent("source/sub/deep/file","kept/alias")) return 5;
    fs::copy("skip","all",O::recursive);
    if (!fs::is_regular_file("all/sub/deep/file")) return 6;
    fs::copy("skip","dirs",O::recursive | O::directories_only);
    if (!fs::is_directory("dirs/sub/deep") || fs::exists("dirs/sub/deep/file")) return 7;
    fs::copy("skip","only");
    if (!fs::exists("only/file") || fs::exists("only/sub")) return 8;
    fs::copy("skip/file","hard",O::create_hard_links);
    if (!fs::equivalent("hard","skip/file")) return 9;
    fs::copy(fs::absolute("skip/file"),"sym",O::create_symlinks);
    if (!fs::is_symlink("sym") || !fs::equivalent("sym","hard")) return 10;
    fs::create_directory_symlink("source/sub","alias-dir");
    fs::copy_symlink("alias-dir","dup-dir");
    if (!fs::is_symlink("dup-dir") || fs::read_symlink("dup-dir")!="source/sub") return 11;
    fs::create_hard_link("hard","second");
    if (!fs::equivalent("second","hard")) return 12;
    fs::create_symlink("missing","broken");
    fs::copy_symlink("broken","broken-again",ec);
    if (ec || fs::read_symlink("broken-again")!="missing") return 13;
    fs::copy("skip","all",O::recursive | O::skip_existing,ec);
    if (ec) return 14;
    fs::copy("skip","all",O::recursive | O::overwrite_existing,ec);
    if (ec) return 15;
    if (!fs::create_directory("mode","source",ec) || ec) return 16;
    if (fs::create_directory("mode","source",ec) || ec) return 17;
    fs::create_hard_link("hard","hard",ec);
    if (ec.value()!=17) return 18;
    auto none=fs::read_symlink("hard",ec);
    if (ec.value()!=22 || !none.empty()) return 19;
    fs::copy("missing","absent",O::recursive,ec);
    if (ec.value()!=2 || fs::exists("absent")) return 20;
    const fs::path target(std::string(450,'x'));
    fs::create_symlink(target,"long-target",ec);
    if (ec || fs::read_symlink("long-target")!=target) return 21;
#if !__STDC_HOSTED__
    // The selected API rejects impossible policies and recursive self-copy.
    fs::copy("source","source/in",O::recursive,ec);
    if (ec.value()!=22 || fs::exists("source/in")) return 22;
    fs::copy("source","bad",O::copy_symlinks|O::skip_symlinks,ec);
    if (ec.value()!=22 || fs::exists("bad")) return 23;
    fs::create_directory("cycle");
    fs::create_directory_symlink(".","cycle/back");
    fs::copy("cycle","cycle-out",O::recursive,ec);
    if (ec.value()!=40 || fs::exists("cycle-out/back")) return 24;
    fs::copy("cycle","cycle-preserved",O::recursive|O::copy_symlinks,ec);
    if (ec || fs::read_symlink("cycle-preserved/back")!=".") return 25;
    fs::create_symlink(fs::path(std::string("a\0b",3)),"bad-link",ec);
    if (ec.value()!=22 || fs::is_symlink("bad-link")) return 26;
#endif
    return 42;
}
