// SPDX-License-Identifier: Apache-2.0
#include <map>
#include <set>
#include <string>
#include <utility>

struct Payload {
    static inline int live = 0;
    int value;
    explicit Payload(int n) : value(n) {
        if (n < 0) throw n;
        ++live;
    }
    Payload(const Payload& p) : value(p.value) { ++live; }
    Payload(Payload&& p) noexcept : value(p.value) { ++live; p.value = 0; }
    ~Payload() { --live; }
};
int main() {
    std::multimap<int, Payload> records;
    auto original = records.emplace(3, 3);
    auto* first = &original->second;
    for (int i=0; i<700; ++i)
        if (i!=3) records.emplace(i%7, i);
    if (records.count(3)!=100 || records.size()!=700 || Payload::live!=700) return 1;
    const auto& view = records;
    auto [it, last] = view.equal_range(3);
    if (&it->second!=first || view.find(3)!=it || last!=view.upper_bound(3)) return 2;
    for (int i=3; i<700; i+=7, ++it)
        if (it==last || it->second.value!=i) return 3;
    if (it!=last) return 4;
    auto copy = records;
    if (copy.size()!=700 || copy.count(6)!=100 || Payload::live!=1400) return 5;
    if (copy.erase(4)!=100 || copy.contains(4) || copy.erase(4)!=0) return 6;
    auto next=records.erase(original);
    if (next!=records.find(3) || next->second.value!=10) return 7;
    try { records.emplace(3,-1); return 8; }
    catch(int code) { if (code!=-1 || records.count(3)!=99 || Payload::live!=1299) return 9; }
    records=std::move(copy);
    records.clear();
    if (Payload::live) return 10;
    std::multiset<std::string,std::greater<>> items;
    items.insert("public");
    items.insert("internal");
    items.emplace("public");
    if (*items.begin()!="public" || items.count("public")!=2) return 11;
    items.erase(items.find("public"));
    if (items.count("public")!=1 || items.erase("internal")!=1) return 12;
    return 42;
}
