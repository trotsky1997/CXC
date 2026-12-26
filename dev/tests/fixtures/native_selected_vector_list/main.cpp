// SPDX-License-Identifier: Apache-2.0
#include <vector>
#include <string>
#include <initializer_list>

int main() {
    // Real driver toolchain.cpp constructs its validation paths this way.
    std::string original("build/unit.obj"), typed("build/typed.json"),
        diagnostic("build/diagnostic.json"), safety(""), dep("build/unit.d");
    const std::vector<std::string> paths={original,typed,diagnostic,safety,dep};
    if (paths.size()!=5 || paths[0]!=original || paths[1]!=typed ||
        paths[2]!=diagnostic || !paths[3].empty() || paths[4]!=dep) return 1;
    if (paths[0].data()==original.data() || paths[1].data()==typed.data()) return 2;
    original="changed";
    if (paths[0]!="build/unit.obj") return 3;
    // Real module_probe.cpp spelling list (implicit char string conversion).
    std::vector<std::string> spellings{"[","["};
    if (spellings.size()!=2 || spellings[0]!="[" || spellings[1]!="[" ||
        spellings[0].data()==spellings[1].data()) return 4;
    std::vector<std::string> staging{"one","two","three"};
    staging={staging[2],staging[0]};
    if (staging.size()!=2 || staging[0]!="three" || staging[1]!="one") return 5;
    std::initializer_list<std::string> backing{"alpha","beta"};
    staging.assign(backing);
    if (staging.size()!=2 || staging[0]!="alpha" || staging[1]!="beta" ||
        staging[0].data()==backing.begin()->data()) return 6;
    staging.assign({});
    if (!staging.empty() || backing.size()!=2 || *backing.begin()!="alpha") return 7;
    // return_tables.cpp actual single-list initial element, not count zero.
    std::vector<std::size_t> starts{0};
    if (starts.size()!=1 || starts[0]!=0) return 8;
    std::size_t component=42;
    std::vector<std::size_t> pending{component};
    if (pending.size()!=1 || pending[0]!=42) return 9;
    pending={static_cast<std::size_t>(17),static_cast<std::size_t>(19)};
    if (pending.size()!=2 || pending[0]!=17 || pending[1]!=19) return 10;
    std::vector<unsigned char> bytes{0,255,128,42};
    if (bytes.size()!=4 || bytes[0]!=0 || bytes[1]!=255 || bytes[2]!=128 || bytes[3]!=42) return 11;
    char left[]="left",right[]="right";
    std::vector<char*> argv{left,right,nullptr};
    if (argv.size()!=3 || argv[0]!=left || argv[1]!=right || argv[2]!=nullptr) return 12;
    // No extra type or fake generic allocator; normal count API still distinct.
    std::vector<std::size_t> counts(3,7);
    if (counts.size()!=3 || counts[0]!=7 || counts[2]!=7) return 13;
    std::vector<std::size_t> empty{};
    if (!empty.empty()) return 14;
    return 42;
}
