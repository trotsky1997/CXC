// SPDX-License-Identifier: Apache-2.0
#include "owner.hpp"
#include <utility>

struct Stats {int live=0,constructed=0,destroyed=0; bool fail=false;};
struct Tracked {
    Stats* stats;
    int value;
    Tracked(Stats& s,int v) noexcept : stats(&s),value(v) { ++stats->live; ++stats->constructed; }
    Tracked(const Tracked& other) : stats(other.stats),value(other.value) {
        if (stats->fail) throw 17;
        ++stats->live;
        ++stats->constructed;
    }
    Tracked(Tracked&& other) noexcept : stats(other.stats),value(other.value) {
        other.value=0;
        ++stats->live;
        ++stats->constructed;
    }
    Tracked& operator=(const Tracked& other) {
        if (other.stats->fail) throw 19;
        value=other.value;
        return *this;
    }
    Tracked& operator=(Tracked&& other) noexcept {
        value=other.value;
        other.value=0;
        return *this;
    }
    ~Tracked() noexcept { --stats->live; ++stats->destroyed; }
};
struct MoveOnly {
    int v;
    explicit MoveOnly(int i) noexcept : v(i) {}
    MoveOnly(const MoveOnly&)=delete;
    MoveOnly(MoveOnly&& other) noexcept : v(other.v) {other.v=0;}
    MoveOnly& operator=(const MoveOnly&)=delete;
    MoveOnly& operator=(MoveOnly&& other) noexcept {v=other.v;other.v=0;return *this;}
};
using Unique=std::expected<MoveOnly,int>;
static_assert(!__is_constructible(Unique,const Unique&));
static_assert(!__is_assignable(Unique&,const Unique&));
static_assert(__is_nothrow_constructible(Unique,Unique&&));
static_assert(__is_trivially_copyable(std::expected<unsigned long,int>));
static_assert(sizeof(std::expected<unsigned long,int>)==16);
static_assert(sizeof(Issue)>64);

int main() {
    Result values=names(3);
    if (!values || values->size()!=3 || values->front()!="an independently owned string payload") return 1;
    Result failure=names(-8);
    if (failure || failure.error().code!="count" || failure.error().context[0]!=-8) return 2;
    auto copied=failure;
    copied.error().context[0]=42;
    if (failure.error().context[0]!=-8) return 3;
    copied=values;
    if (!copied || copied->size()!=3) return 4;
    values=std::move(failure);
    if (values || values.error().context[0]!=-8 || failure) return 5;
    auto status=validate(-3);
    if (status || status.error().context[0]!=-3) return 6;
    status=validate(4);
    if (!status) return 7;
    *status;
    Unique move=MoveOnly(3);
    Unique moved=std::move(move);
    if (!moved || moved->v!=3 || !move || move->v!=0) return 8;
    moved=std::unexpected(13);
    if (moved || moved.error()!=13) return 9;
    Stats s;
    {
        using Both=std::expected<Tracked,Tracked>;
        Both a=Tracked(s,1);
        Both b=std::unexpected(Tracked(s,2));
        if (s.live!=2) return 10;
        s.fail=true;
        try {a=b;return 11;} catch(int n) {if(n!=17)return 12;}
        if (!a || a->value!=1 || b || b.error().value!=2 || s.live!=2) return 13;
        try {b=a;return 14;} catch(int n) {if(n!=17)return 15;}
        if (b || !a || s.live!=2) return 16;
        try {Both rejected(a);return 17;} catch(int n) {if(n!=17)return 18;}
        if (s.live!=2) return 19;
        std::expected<void,Tracked> ok;
        std::expected<void,Tracked> err=std::unexpected(Tracked(s,3));
        try {ok=err;return 20;} catch(int n) {if(n!=17)return 21;}
        if (!ok || err || s.live!=3) return 22;
        s.fail=false;
        ok=err;
        if (ok || ok.error().value!=3 || s.live!=4) return 23;
        a=b;
        if (a || a.error().value!=2 || s.live!=4) return 24;
        s.fail=true;
        try {a=b;return 25;} catch(int n) {if(n!=19)return 26;}
        if (a || a.error().value!=2 || s.live!=4) return 27;
        a=a;
        a=std::move(a);
        if (a || a.error().value!=2 || s.live!=4) return 28;
        s.fail=false;
        a=Tracked(s,5);
        b=std::move(a);
        if (!b || b->value!=5 || !a || a->value || s.live!=4) return 29;
    }
    return s.live==0 && s.destroyed==s.constructed ? 42 : 30;
}
