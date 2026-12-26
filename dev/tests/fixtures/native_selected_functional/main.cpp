// SPDX-License-Identifier: Apache-2.0
#if defined(CX_FUNCTIONAL_SOURCE_PROBE)
#include "../../../../sdk/runtime/include/cx/native_functional.hpp"
#else
#include <functional>
#endif

enum class SortToken : unsigned { first=1, second=2 };
namespace std {
// The actual vendor specializes std::less and std::hash class templates.
template<> struct less<SortToken> {
    bool operator()(SortToken a,SortToken b) const noexcept {
        return static_cast<unsigned>(a)<static_cast<unsigned>(b);
    }
};
template<> struct hash<SortToken> {
    size_t operator()(SortToken a) const noexcept { return static_cast<size_t>(a); }
};
}
enum class Event : std::uint8_t { key, value };
struct Record { int nodes; int limit; int cleanup; };
struct Limit { int code; int depth; };
struct Guard { Record* value; ~Guard() noexcept { ++value->cleanup; } };
struct Counts { int copy; int move; int release; int live; int calls; };
struct Predicate {
    Counts* counts;
    bool owns;
    explicit Predicate(Counts* c) noexcept : counts(c),owns(true) { ++counts->live; }
    Predicate(const Predicate& other) noexcept : counts(other.counts),owns(true) {
        ++counts->copy; ++counts->live;
    }
    Predicate(Predicate&& other) noexcept : counts(other.counts),owns(other.owns) {
        ++counts->move; other.owns=false;
    }
    ~Predicate() noexcept {
        if (owns) { ++counts->release; --counts->live; }
    }
    bool operator()(int depth,Event event,Record& value) const {
        Guard cleanup{&value};
        ++counts->calls;
        if (value.nodes>=value.limit) throw Limit{9,depth};
        ++value.nodes;
        return event!=Event::value;
    }
};
using Callback=std::function<bool(int,Event,Record&)>;

bool function_message(const char* text) {
    const char expected[]="std::bad_function_call";
    if (!text) return false;
    for (unsigned i=0;i<sizeof(expected);++i)
        if (text[i]!=expected[i]) return false;
    return true;
}

int main() {
    if (!std::less<int>{}(1,2) || std::less<int>{}(2,1) ||
        !std::less<>{}(2,3u) || !std::equal_to<>{}(5,5u) ||
        std::equal_to<int>{}(2,3) ||
        !std::less<SortToken>{}(SortToken::first,SortToken::second) ||
        std::hash<SortToken>{}(SortToken::second)!=2) return 1;
    const char a_bytes[3]={'a',0,'b'};
    const char b_bytes[3]={'a',0,'c'};
    const char high_bytes[1]={static_cast<char>(255)};
    std::string a(a_bytes,3),b(b_bytes,3),high(high_bytes,1);
    if (!std::less<std::string>{}(a,b) || !std::less<>{}(a,high) ||
        std::equal_to<>{}(a,b) || !std::equal_to<std::string>{}(a,a) ||
        std::hash<std::string>{}(a)!=(97UL*131UL*131UL+98UL) ||
        std::hash<std::string>{}(high)!=255UL) return 2;
    if (std::hash<bool>{}(true)!=1 ||
        std::hash<std::int64_t>{}(-1)!=static_cast<std::size_t>(-1) ||
        std::hash<std::uint64_t>{}(17)!=17 ||
        std::hash<std::uint8_t>{}(255)!=255 ||
        std::hash<double>{}(0.0)!=std::hash<double>{}(-0.0) ||
        std::hash<double>{}(1.0)!=0x3ff0000000000000UL) return 3;
    Counts counts{0,0,0,0,0};
    Record record{0,1,0};
    {
        Predicate supplied(&counts);
        Callback empty=nullptr;
        Callback empty_copy(empty);
        if (empty||empty_copy) return 4;
        // Actual lvalue converting construction copies exactly once.
        Callback first=supplied;
        if (!first || counts.copy!=1 || counts.move!=0 || counts.live!=2) return 5;
        const Callback& view=first;
        if (!view(1,Event::key,record) || record.nodes!=1 || record.cleanup!=1) return 6;
        Callback copied(view);
        Callback moved(cx::rt::move(copied));
        if (copied || !moved || counts.copy!=2 || counts.move!=1 || counts.live!=3) return 7;
        bool caught=false;
        try { moved(4,Event::value,record); return 8; }
        catch (const Limit& reason) { caught=reason.code==9 && reason.depth==4; }
        if (!caught || !moved || record.nodes!=1 || record.cleanup!=2) return 9;
        record.limit=2;
        if (view(2,Event::value,record) || record.nodes!=2 || record.cleanup!=3) return 10;
        caught=false;
        try { empty(0,Event::key,record); return 11; }
        catch (const std::bad_function_call& reason) { caught=function_message(reason.what()); }
        if (!caught || record.nodes!=2 || record.cleanup!=3) return 12;
        caught=false;
        try { copied(0,Event::key,record); return 13; }
        catch (const std::exception& reason) { caught=function_message(reason.what()); }
        if (!caught || record.nodes!=2 || record.cleanup!=3 || counts.calls!=3) return 14;
    }
    if (counts.copy!=2 || counts.move!=1 || counts.release!=3 || counts.live!=0 || counts.calls!=3) return 15;
    // This is the real vendor call shape: lvalue reference-capturing lambda,
    // transferred by value and copied from a const owner before invocation.
    int observed=0;
    auto target=[&](int depth,Event event,Record& value) {
        observed+=depth;
        ++value.nodes;
        return event==Event::key;
    };
    Callback from_lambda=target;
    const Callback const_copy(from_lambda);
    if (!const_copy(7,Event::key,record) || observed!=7 || record.nodes!=3) return 16;
    return 42;
}
