// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <deque>
#include <iterator>
#include <queue>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

static_assert(std::is_void_v<const volatile void>);
static_assert(std::is_void<void>::value && !std::is_void_v<void*> && !std::is_void_v<int>);
using Rows = std::deque<int>;
static_assert(std::is_same_v<decltype(*std::declval<const Rows&>().begin()), const int&>);
static_assert(!std::is_convertible_v<Rows::const_iterator, Rows::iterator>);

struct Explicit {
    int value;
    explicit Explicit(int v) : value(v) {}
};
static_assert(!std::is_convertible_v<int, std::optional<Explicit>>);
static_assert(std::is_constructible_v<std::optional<Explicit>, int>);
std::optional<std::string_view> token(const std::string& name) { return name; }

struct Entry {
    static inline int live = 0;
    int version;
    explicit Entry(int n) : version(n) { ++live; }
    Entry(const Entry&) = delete;
    Entry(Entry&& other) noexcept : version(other.version) { other.version = -1; ++live; }
    Entry& operator=(Entry&& other) noexcept {
        version = other.version;
        other.version = -1;
        return *this;
    }
    ~Entry() { --live; }
};

struct Copied {
    static inline int live = 0;
    int value;
    explicit Copied(int n) : value(n) { ++live; }
    Copied(const Copied& item) : value(item.value) {
        if (value == 3) throw 63;
        ++live;
    }
    ~Copied() { --live; }
};

int queue() {
    const std::string input("a\0b",3);
    std::deque<std::string> names{input};
    if (names.size()!=1 || names.front()!=input) return 20;
    names.front()[0]='z';
    if (input[0]!='a') return 21;
    try { std::deque<Copied> rejected{Copied(1), Copied(2), Copied(3)}; return 22; }
    catch (int n) { if (n!=63 || Copied::live) return 23; }
    Rows q;
    for (int n = 0; n < 480; ++n) q.push_back(n);
    for (int n = 0; n < 384; ++n) q.pop_front();
    for (int n = 480; n < 780; ++n) q.push_back(n);
    auto saved = q.begin() + 205;
    int* location = &*saved;
    auto it = q.erase(q.cbegin(), q.cbegin() + 137);
    if (*it != 521 || saved != q.begin() + 68 || *saved != 589 || &*saved != location) return 1;
    if (q.end() - saved != 191 || saved[-65] != 524 || saved < q.cbegin()) return 2;
    it = q.erase(17 + q.begin());
    if (*it != 539 || q[16] != 537 || q.size() != 258) return 3;
    it = q.erase(q.cend() - 19, q.cend() - 4);
    if (*it != 776 || *(it - 1) != 760 || q.size() != 243) return 4;
    if (q.erase(q.end() - 1) != q.end() || q.back() != 778) return 5;
    if (q.erase(q.begin(), q.begin()) != q.begin()) return 6;
    std::deque<Entry> entries;
    for (int i = 0; i < 900; ++i) entries.emplace_back(i);
    auto resident = entries.begin() + 701;
    auto moved = std::move(entries);
    if (resident != moved.begin() + 701 || resident->version != 701) return 7;
    for (auto i = moved.begin(); i != moved.end();) {
        if (i->version % 3 == 0) i = moved.erase(i);
        else ++i;
    }
    int count = 0;
    const auto& readonly = moved;
    for (const auto& item : readonly) {
        if (item.version != 3 * (count / 2) + count % 2 + 1) return 8;
        ++count;
    }
    if (count != 600 || Entry::live != 600) return 9;
    moved.erase(moved.cbegin(), moved.cend());
    if (Entry::live || !moved.empty()) return 10;
    return 0;
}

struct Reading { int n; };
struct Threshold { int n; };
bool operator==(const Reading& r, const Threshold& t) { return r.n < t.n; }
bool operator==(const Threshold& t, const Reading& r) { return t.n == r.n; }
int dispatch() {
    const int direction = -1;
    auto compare=[&](int a,int b){return direction*a < direction*b;};
    std::vector<int> values{3, 9, 3, 7, -1};
    std::priority_queue<int,std::vector<int>,decltype(compare)> first(compare,values);
    if (first.size()!=5 || values[0]!=3 || first.top()!=-1) return 24;
    first.pop();
    if (first.top()!=3) return 25;
    std::priority_queue<int,std::vector<int>,decltype(compare)> second(compare,std::move(values));
    for (int expected:{-1,3,3,7,9}) {
        if (second.empty() || second.top()!=expected) return 26;
        second.pop();
    }
    if (!second.empty()) return 27;
    std::vector<std::string> flags{"a","-fmodules","b","-fmodules","c"};
    if (std::erase(flags,"-fmodules")!=2 || flags.size()!=3 || flags[1]!="b" || flags[2]!="c") return 28;
    if (std::erase(flags,"-fmodules")!=0) return 29;
    std::optional<int> empty;
    if (empty==0 || 0==empty || !(empty!=0) || !(empty==std::nullopt)) return 30;
    const std::optional<Reading> reading(Reading{2});
    const Threshold threshold{3};
    if (!(reading==threshold) || threshold==reading || !(threshold!=reading)) return 31;
    return 0;
}

int ordered_ranges() {
    using Item = std::pair<int,int>;
    const Item a[] = {{9,1},{7,2},{7,3},{7,4},{5,5},{3,6},{1,7}};
    const Item b[] = {{8,8},{7,9},{7,10},{5,11},{5,12}};
    auto descending=[](const Item& x,const Item& y){ return x.first > y.first; };
    std::vector<Item> same;
    std::set_intersection(a,a+7,b,b+5,std::back_inserter(same),descending);
    if (same.size()!=3 || same[0].second!=2 || same[1].second!=3 || same[2].second!=5) return 32;
    Item kept[7]{};
    if (std::set_difference(a,a+7,b,b+5,kept,descending)!=kept+4 ||
        kept[0].second!=1 || kept[1].second!=4 || kept[2].second!=6 || kept[3].second!=7) return 33;
    if (std::set_intersection(a,a+7,b,b,kept)!=kept ||
        std::set_difference(a,a,b,b+5,kept)!=kept) return 34;
    std::map<int,int> nodes;
    for (int i=0;i<31;++i) nodes[i]=i+1;
    auto* stable=&nodes.at(17);
    int visits=0;
    auto even=[&](const auto& item){ ++visits; return item.first%2==0; };
    if (std::erase_if(nodes,even)!=16 || visits!=31 || nodes.size()!=15 ||
        &nodes.at(17)!=stable || *stable!=18) return 35;
    if (std::erase_if(nodes,even) || visits!=46 ||
        std::erase_if(nodes,[](const auto&){return true;})!=15 || !nodes.empty()) return 36;
    return 0;
}

int main() {
    if (int error = ordered_ranges()) return error;
    if (int error = dispatch()) return error;
    if (int error = queue()) return error;
    const std::string name("abc\0q", 5);
    auto view = token(name);
    if (!view || view->data() != name.data() || view->size() != 5 || (*view)[4] != 'q') return 11;
    std::optional<Explicit> direct(42);
    if (!direct || direct->value != 42) return 12;
    std::u8string path(u8"//server\0name", 13);
    if (!path.starts_with(u8"//") || path.starts_with(u8"\\\\") || !path.starts_with(u8'/') ||
        !path.ends_with(u8"name") || !path.ends_with(u8'e') ||
        !path.ends_with(std::u8string(u8"\0name", 5)) || path.starts_with(u8"//server/workspace")) return 13;
    const std::u8string empty;
    if (!empty.starts_with(u8"") || empty.starts_with(u8'/') || empty.ends_with(u8'/')) return 14;
    std::map<std::string, Entry> states;
    auto added = states.insert_or_assign(name, Entry(1));
    if (!added.second || added.first->second.version != 1) return 15;
    auto key = name;
    auto* original = &added.first->second;
    Entry update(7);
    auto replaced = states.insert_or_assign(std::move(key), std::move(update));
    if (replaced.second || &replaced.first->second != original || original->version != 7 ||
        key != name || update.version != -1 || states.size() != 1) return 16;
    if (!states.insert_or_assign(std::string("other"), Entry(9)).second || states.size() != 2) return 17;
    return 42;
}
