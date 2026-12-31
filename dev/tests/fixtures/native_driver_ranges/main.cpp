// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_loops.hpp"
#include "support/small_list.h"
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {
struct First { int value; };
struct Second { int value; };
struct Both : First, Second {};

struct Counted {
    int* live;
    int* credit;
    Counted(int& current, int& remaining) noexcept : live(&current), credit(&remaining) { ++*live; }
    Counted(Counted&& other) noexcept : live(other.live), credit(other.credit) { ++*live; }
    Counted(const Counted& other) : live(other.live), credit(other.credit) {
        if (--*credit == 0) throw 9;
        ++*live;
    }
    Counted& operator=(const Counted&) = default;
    Counted& operator=(Counted&&) = default;
    ~Counted() { --*live; }
};

int ranges()
{
    const unsigned char input[] = { 0, 128, 255, 1 };
    std::vector<char> text(input, input + 4);
    std::vector<unsigned char> roundtrip;
    roundtrip.assign(text.begin(), text.end());
    for (unsigned i = 0; i < 4; ++i)
        if (roundtrip[i] != input[i]) return 1;
    Both value{{3},{42}};
    Both* ptrs[] = { &value, nullptr };
    std::vector<const Second*> bases(ptrs, ptrs + 2);
    if (bases[0] != static_cast<Second*>(&value) || bases[0]->value != 42 || bases[1]) return 2;
    std::vector<std::string> words{"front", "tail"};
    const size_t n = words.capacity() + 1;
    auto first = words.insert(words.begin() + 1, n, words.back());
    if (first != words.begin() + 1 || words.size() != n + 2 || words.front() != "front") return 3;
    for (size_t i = 1; i < words.size(); ++i) if (words[i] != "tail") return 4;
    if (words.insert(words.end(), 0, words[0]) != words.end()) return 5;
    auto pair = words.insert(words.begin() + 1, {"first", "second"});
    if (*pair != "first" || *(pair+1) != "second") return 6;
    try { words.insert(words.begin(), words.max_size(), words[1]); return 7; }
    catch (const std::length_error&) {}
    const auto count = words.size();
    size_t visited = 0;
    if (std::erase_if(words, [&](const std::string& s){ ++visited; return s == "tail"; }) != n+1 ||
        visited != count || words.size() != 3 || words[1] != "first" || words[2] != "second") return 8;
    std::vector<int> empty;
    if (std::erase_if(empty, [](int){return true;}) != 0) return 9;
    int live = 0, credit = 3;
    {
        std::vector<Counted> owned;
        owned.emplace_back(live, credit);
        const auto* original = owned.data();
        try { owned.insert(owned.begin(), owned.capacity() + 3, owned.front()); return 10; }
        catch (int e) { if (e != 9 || live != 1 || owned.size() != 1 || original != owned.data()) return 11; }
    }
    if (live) return 12;
    return 0;
}

int maps()
{
    std::set<int> nodes;
    for (int i = 0; i < 100; i += 2) nodes.emplace_hint(nodes.end(), i);
    for (int i = 1; i < 100; i += 2) nodes.emplace_hint(nodes.lower_bound(i), i);
    for (int i = 99; i >= 0; --i) if (*nodes.emplace_hint(nodes.begin(), i) != i) return 13;
    if (nodes.size() != 100) return 14;
    std::vector<int> expected(100);
    std::iota(expected.begin(), expected.end(), 0);
    std::vector<int> order(nodes.begin(), nodes.end());
    if (order != expected) return 15;
    order.assign(nodes.begin(), nodes.end());
    order.insert(order.end(), nodes.begin(), nodes.end());
    if (order.size() != 200 || order[199] != 99 || order[100] != 0) return 16;
    std::map<std::pair<int,int>,std::string> pairs;
    pairs.emplace_hint(pairs.end(), std::make_pair(2, 4), "two");
    pairs.emplace_hint(pairs.begin(), std::make_pair(1, 3), "one");
    pairs.emplace_hint(pairs.begin(), std::make_pair(2, 4), "repeated");
    const auto& read = pairs;
    if (pairs.size() != 2 || read.find({1,3}) == read.end() ||
        read.lower_bound({1,4})->second != "two" || read.upper_bound({2,4}) != read.end()) return 17;
    const std::pair<int,std::string> item{42,"answer"};
    std::unordered_map<int,std::string> table;
    if (!table.emplace(item).second || table.emplace(item).second ||
        !table.emplace(std::make_pair(1, std::string("first"))).second || table.size() != 2 ||
        table.at(42) != "answer" || item.second != "answer") return 18;
    return 0;
}

int small()
{
    SmallList<int,2> a;
    a.push_back(1);
    auto* inline_storage = a.data();
    SmallList<int,2> b(std::move(a));
    if (!a.empty() || b.data() == inline_storage || b[0] != 1) return 19;
    b.push_back(2);
    b.push_back(3);
    auto* heap = b.data();
    a = std::move(b);
    if (!b.empty() || a.data() != heap || a.size() != 3 || a.back() != 3) return 20;
    b.push_back(4);
    std::vector<SmallList<int,2>> storage;
    storage.push_back(std::move(a));
    storage.push_back(std::move(b));
    storage.reserve(storage.capacity() + 1);
    if (storage[0].data() != heap || storage[1].back() != 4 || !a.empty() || !b.empty()) return 21;
    storage[0] = std::move(storage[1]);
    if (!storage[1].empty() || storage[0].back() != 4 || storage[0].data() == storage[1].data()) return 22;
    return 0;
}

int loops()
{
    using namespace cxc::gpu_compile;
    LowirCfg cfg;
    cfg.entry=0;
    // 0->1->2->3->4, 3->2, 4->1, 2->1, 5 unreachable with a self-loop.
    cfg.block_ids={0,1,2,3,4,5};
    cfg.predecessor_offsets={0,0,3,5,6,7,8};
    cfg.predecessors={0,2,4,1,3,2,3,5};
    auto dom=dominators(cfg.predecessor_offsets,cfg.predecessors,{0},Device::cpu);
    if (!dom || dom.used!=Device::cpu || dom.value.reachable[5]) return 23;
    auto forest=lowir_loops(cfg,dom.value);
    if (!forest.ok || forest.loops.size()!=2 || forest.loops[0].header!=1 ||
        forest.loops[0].latches.size()!=2 || forest.loops[1].header!=2 ||
        forest.loops[1].parent!=0 || forest.loops[1].members.size()!=2) return 24;
    cfg.predecessor_offsets[2]=8;
    if (lowir_loops(cfg,dom.value).ok) return 25;

    cfg.block_ids={0,1,2,3};
    cfg.predecessor_offsets={0,0,2,4,6};
    cfg.predecessors={0,2,0,1,2,3};
    auto second=dominators(cfg.predecessor_offsets,cfg.predecessors,{0},Device::cpu);
    if (!second) return 26;
    auto cycle=lowir_loops(cfg,second.value);
    if (cycle.ok || cycle.irreducible_regions.size()!=1 ||
        cycle.irreducible_regions[0].entries.size()!=2 || cycle.loops.size()!=1 ||
        cycle.loops[0].header!=3 || cycle.loops[0].members.size()!=1) return 27;
    return 0;
}
}
int main()
{
    if (int failure = ranges()) return failure;
    if (int failure = maps()) return failure;
    if (int failure = small()) return failure;
    if (int failure = loops()) return failure;
    return 42;
}
