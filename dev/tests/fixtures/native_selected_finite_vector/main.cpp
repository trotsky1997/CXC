// SPDX-License-Identifier: Apache-2.0
#include <vector>
#include <string>
#include <utility>
#include <type_traits>
#include <cx/native_output.hpp>

using Strings = std::vector<std::string>;
using cx::rt::finite_vector_detail::owner;
static_assert(std::is_same<Strings::value_type,std::string>::value);
static_assert(std::is_same<std::vector<char*>::value_type,char*>::value);
static_assert(std::is_same<std::vector<std::size_t>::value_type,std::size_t>::value);
static_assert(std::is_same<std::vector<unsigned char>::value_type,unsigned char>::value);

int main() {
    const char* raw[4] = {"cx","--mode","native","path"};
    // Actual CXC main constructs Strings(argv,argv+argc), not a fake
    // prebuilt string vector. Each C string obtains its own real owner.
    Strings args(raw,raw+4);
    if (args.size()!=4 || args[0]!="cx" || args[1]!="--mode" ||
        args[2]!="native" || args[3]!="path") return 1;
    Strings cmd(1,args[0]);
    cmd.push_back(args[1]);
    cmd.push_back(std::string("local"));
    cmd.reserve(8);
    if (cmd.capacity()<8 || cmd.size()!=3 || cmd.front()!="cx" || cmd.back()!="local") return 2;
    if (cmd.insert(cmd.end(),args.begin()+2,args.end())!=cmd.begin()+3 ||
        cmd.size()!=5 || cmd[3]!="native" || cmd[4]!="path") return 3;

    Strings alias;
    alias.reserve(1);
    alias.push_back("one");
    alias.push_back(alias[0]); // lvalue alias plus genuine growth
    if (alias.size()!=2 || alias[0]!="one" || alias[1]!="one") return 4;
    alias[0][0]='O';
    if (alias[1]!="one") return 5;
    alias.push_back(std::move(alias[1])); // move source relocated by growth
    if (alias.size()!=3 || alias[0]!="One" || !alias[1].empty() || alias[2]!="one") return 6;

    Strings edits;
    edits.push_back("a"); edits.push_back("d");
    Strings additions;
    additions.push_back("b"); additions.push_back("c");
    if (edits.insert(edits.begin()+1,additions.begin(),additions.end())!=edits.begin()+1 ||
        edits.size()!=4 || edits[0]!="a" || edits[1]!="b" || edits[2]!="c" || edits[3]!="d") return 7;
    if (edits.insert(edits.begin()+2,std::string("x"))!=edits.begin()+2 ||
        edits.size()!=5 || edits[2]!="x" || edits[3]!="c" || edits[4]!="d") return 8;
    if (edits.insert(edits.begin()+1,edits.begin()+3,edits.end())!=edits.begin()+1 ||
        edits.size()!=7 || edits[0]!="a" || edits[1]!="c" || edits[2]!="d" ||
        edits[3]!="b" || edits[4]!="x" || edits[5]!="c" || edits[6]!="d") return 9;
    if (edits.erase(edits.begin()+2)!=edits.begin()+2 || edits.size()!=6 ||
        edits[2]!="b" || edits[3]!="x") return 10;
    if (edits.erase(edits.begin()+3,edits.begin()+5)!=edits.begin()+3 ||
        edits.size()!=4 || edits[0]!="a" || edits[1]!="c" || edits[2]!="b" || edits[3]!="d") return 11;

    // Real production argv construction pattern (dev/cxc.cpp):
    // copy command strings into a live owner, then build a pointer vector.
    // No pointer outlives the string owner nor follows its mutation.
    Strings storage(edits);
    edits[0][0]='q';
    std::vector<char*> argv;
    for (std::string& arg:storage) argv.push_back(&arg[0]);
    argv.push_back(nullptr);
    if (argv.size()!=5 || argv[4]!=nullptr || storage[0]!="a" ||
        argv[0]!=storage[0].data() || argv[1]!=storage[1].data() ||
        argv[2][0]!='b' || argv[3][0]!='d' || argv[3][1]!='\0') return 12;

    Strings copied;
    copied=storage;
    Strings moved(std::move(copied));
    if (!copied.empty() || copied.data()!=nullptr || moved.size()!=4 || moved[3]!="d") return 13;
    copied.push_back("reuse");
    copied=std::move(moved);
    if (!moved.empty() || copied[0]!="a" || copied.size()!=4) return 14;
    copied.resize(6,std::string("new"));
    if (copied.size()!=6 || copied[4]!="new" || copied[5]!="new") return 15;
    copied.pop_back(); copied.resize(2);
    if (copied.size()!=2 || copied[1]!="c") return 16;
    copied.clear();
    if (!copied.empty() || copied.capacity()<2) return 17;

    // Exact additional actual driver element types: positions and bytes.
    std::vector<std::size_t> positions(3,static_cast<std::size_t>(7));
    positions.push_back(42);
    positions.insert(positions.begin()+1,static_cast<std::size_t>(19));
    positions.erase(positions.begin()+2);
    positions.resize(6);
    if (positions.size()!=6 || positions[0]!=7 || positions[1]!=19 ||
        positions[2]!=7 || positions[3]!=42 || positions[4]!=0 || positions[5]!=0) return 18;
    std::vector<unsigned char> bytes(5);
    if (bytes[0]!=0 || bytes[4]!=0) return 19;
    unsigned char raw_bytes[4] = {0,255,128,42};
    bytes.assign(raw_bytes,raw_bytes+4);
    bytes.resize(6,static_cast<unsigned char>(7));
    bytes.pop_back();
    if (bytes.size()!=5 || bytes[0]!=0 || bytes[1]!=255 ||
        bytes[2]!=128 || bytes[3]!=42 || bytes[4]!=7) return 20;
    std::vector<char*> nulls(2);
    if (nulls.size()!=2 || nulls[0]!=nullptr || nulls[1]!=nullptr) return 21;

    // Actual fallible core, not a trap-only standard wrapper. Bad
    // C-string range includes a real null between valid sources; all
    // completed copies before rejection must be destroyed.
    owner<std::string> rollback;
    const char* initial[2]={"keep","tail"};
    if (!rollback.try_assign(initial,initial+2) || !rollback.try_reserve(8)) return 22;
    const char* bad[3]={"valid",nullptr,"last"};
    std::string* held=rollback.data();
    const auto before=rollback.capacity();
    if (rollback.try_insert(2,bad,bad+3) || rollback.data()!=held ||
        rollback.size()!=2 || rollback.capacity()!=before ||
        rollback.at(0)!="keep" || rollback.at(1)!="tail") return 23;
    if (rollback.try_insert(1,bad,bad+3) || rollback.try_assign(bad,bad+3) ||
        rollback.data()!=held || rollback.size()!=2 || rollback.at(1)!="tail") return 24;
    if (rollback.try_reserve(cx::rt::finite_vector_detail::maximum_count<std::string>()+1) ||
        rollback.data()!=held || rollback.size()!=2) return 25;
    const std::string* none=nullptr;
    if (!rollback.try_assign(none,none) || rollback.size()!=0) return 26;

    std::allocator<std::string> allocator;
    std::string* uninitialized=allocator.allocate(2);
    if (!uninitialized) return 27;
    allocator.deallocate(uninitialized,2);

    cx::native::OutputStream& out = cx::native::standard_output();
    for(std::size_t i=0;i<storage.size();++i) {
        if(i) out.character('|');
        out.write(argv[i],storage[i].size());
    }
    out.character('\n').write(reinterpret_cast<const char*>(bytes.data()),bytes.size()).flush();
    if (!out.good()) return 28;
    return 42;
}
