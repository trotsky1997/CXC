// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <vector>

int consume_argv(int argc, char** argv); // same separate-TU ABI as cxc_native_main

int main() {
    using Strings = std::vector<std::string>;
    const char* raw[] = {"cxc", "--backend=native", "work dir/unit.cpp", "", "--target=linux"};
    Strings cmd(raw, raw+5);
    // Match the actual dev/cxc.cpp final handoff: independently own the
    // command, build pointer table from the live owner, append null.
    Strings storage(cmd);
    std::vector<char*> argv;
    for (std::string& arg : storage) argv.push_back(&arg[0]);
    argv.push_back(nullptr);
    char** table=argv.data();
    if (argv.size()!=6 || table[5]!=nullptr || &table[0]!=&argv[0]) return 1;
    for (std::size_t i=0;i<storage.size();++i)
        if (&table[i]!=&argv[i] || table[i]!=storage[i].data()) return 2;
    // The callee sees only argc and the contiguous table, not any owner.
    if (consume_argv(static_cast<int>(cmd.size()),argv.data())!=42) return 3;
    // Borrow complete. Neither the callee nor caller modified/moved the owners.
    if (storage.size()!=5 || argv.data()!=table || argv.size()!=6 ||
        storage[0]!="cxc" || storage[1]!="--backend=native" ||
        storage[2]!="work dir/unit.cpp" || !storage[3].empty() ||
        storage[4]!="--target=linux" || table[5]!=nullptr) return 4;
    for (std::size_t i=0;i<storage.size();++i)
        if (table[i]!=storage[i].data()) return 5;
    return 42;
}
