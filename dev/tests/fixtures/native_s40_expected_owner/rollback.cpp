// SPDX-License-Identifier: Apache-2.0
#include <expected>
#include <utility>

struct Wide { unsigned long words[12]; };
static_assert(sizeof(Wide)>64 && __is_trivially_copyable(Wide));
struct State { int values=0,errors=0; bool fail=false; };
struct Rejection {
    State* state;
    int reason;
    Rejection(State& s,int code) noexcept : state(&s),reason(code) { ++state->errors; }
    Rejection(const Rejection& o) noexcept : state(o.state),reason(o.reason) { ++state->errors; }
    Rejection(Rejection&& o) noexcept : state(o.state),reason(o.reason) { ++state->errors; o.reason=0; }
    Rejection& operator=(const Rejection&)=default;
    Rejection& operator=(Rejection&&)=default;
    ~Rejection() noexcept { --state->errors; }
};
struct Index {
    State* state;
    int line;
    Index(State& s,int n) : state(&s),line(n) { ++state->values; }
    Index(const Index& o) : state(o.state),line(o.line) {
        if (state->fail) throw 73;
        ++state->values;
    }
    Index(Index&& o) : state(o.state),line(o.line) {
        if (state->fail) throw 74;
        ++state->values;
        o.line=0;
    }
    Index& operator=(const Index&)=default;
    Index& operator=(Index&&)=default;
    ~Index() noexcept { --state->values; }
};
using Result=std::expected<Index,Rejection>;
static_assert(!__is_nothrow_constructible(Result,Index&&));
static_assert(!__is_nothrow_constructible(Result,Result&&));
static_assert(!__is_nothrow_assignable(Result&,Result&&));
int main() {
    State s;
    {
        Result a=Index(s,17);
        Result b=std::unexpected(Rejection(s,39));
        s.fail=true;
        try { b=a; return 1; } catch (int n) { if(n!=73)return 2; }
        if (b || b.error().reason!=39 || s.errors!=1 || s.values!=1) return 3;
        try { b=std::move(a); return 4; } catch (int n) { if(n!=74)return 5; }
        if (b || b.error().reason!=39 || !a || a->line!=17 || s.errors!=1 || s.values!=1) return 6;
        try { Result moved(std::move(a)); return 7; } catch (int n) { if(n!=74)return 8; }
        try { Result value(Index(s,16)); return 9; } catch (int n) { if(n!=74)return 10; }
        if (b || b.error().reason!=39 || !a || a->line!=17 || s.errors!=1 || s.values!=1) return 11;
        s.fail=false;
        b=a;
        if (!b || b->line!=17 || s.values!=2 || s.errors) return 12;
        b=std::unexpected(Rejection(s,40));
        b=std::move(a);
        if (!b || b->line!=17 || !a || a->line || s.values!=2 || s.errors) return 13;
    }
    if (s.values || s.errors) return 14;
    Wide wide{};
    wide.words[11]=77;
    std::expected<Wide,int> a=wide;
    std::expected<Wide,int> b=std::unexpected(16);
    b=a;
    a->words[11]=0;
    if (!b || b->words[11]!=77) return 15;
    std::expected<void,Wide> status=std::unexpected(wide);
    std::expected<int,Wide> count=std::unexpected(wide);
    if (status || status.error().words[11]!=77 || count || count.error().words[11]!=77) return 16;
    {
        Result ok=Index(s,81);
        bool called=false;
        auto kept=std::move(ok).transform_error([&](Rejection&&) { called=true; return 0; });
        if (called || !kept || kept->line!=81 || !ok || ok->line) return 17;
        Result input=std::unexpected(Rejection(s,42));
        const Result& view=input;
        auto copied=input.transform_error([](Rejection& e) { return e.reason; });
        auto observed=view.transform_error([](const Rejection& e) { return e.reason; });
        auto moved_view=std::move(view).transform_error([](const Rejection&& e) { return e.reason; });
        if (copied || observed || moved_view || copied.error()!=42 || observed.error()!=42 ||
            moved_view.error()!=42) return 18;
        try {
            input.transform_error([](Rejection&) -> int { throw 75; });
            return 19;
        } catch (int n) { if(n!=75)return 20; }
        auto taken=std::move(input).transform_error([](Rejection&& e) { return std::move(e); });
        if (taken || taken.error().reason!=42 || input || input.error().reason) return 21;
    }
    if (s.values || s.errors) return 22;
    return 42;
}
