// SPDX-License-Identifier: Apache-2.0
#include <expected>
#include <string>
#include <utility>
#include <variant>

std::expected<int,std::string> literal() { return std::unexpected("diagnostic"); }

struct Detail {
    static inline int live=0;
    int code;
    explicit Detail(const int& n) : code(n) { ++live; }
    explicit Detail(int&& n) : code(n+1) {
        if (n<0) throw n;
        n=0;
        ++live;
    }
    Detail(Detail&& other) noexcept : code(other.code) { ++live; }
    ~Detail() noexcept { --live; }
};

int main() {
    auto a=literal();
    if (a || a.error()!="diagnostic") return 1;
    const auto b=std::unexpected("context");
    std::expected<void,std::string> c=b;
    if (c || c.error()!="context") return 2;
    {
        const std::unexpected<int> src(7);
        std::expected<int,Detail> d(src);
        std::unexpected<int> move(9);
        std::expected<void,Detail> e(std::move(move));
        if (d || d.error().code!=7 || e || e.error().code!=10 || move.error()!=0) return 3;
        if (Detail::live!=2) return 4;
        try {
            std::expected<int,Detail> failed(std::unexpected<int>(-11));
            return 5;
        } catch (int n) {
            if (n!=-11 || Detail::live!=2) return 6;
        }
    }
    using Narrow=std::expected<std::string,int>;
    using Rich=std::expected<std::string,std::variant<unsigned,int>>;
    static_assert(!__is_convertible(std::expected<int,int>,std::expected<int,Detail>));
    const Narrow source=std::string("state");
    Rich copied=source;
    Narrow failed=std::unexpected(19);
    Rich reported=std::move(failed);
    if (!copied || *copied!="state" || reported || std::get<int>(reported.error())!=19) return 8;
    Narrow next=std::string("move");
    Rich moved=std::move(next);
    if (!moved || *moved!="move" || !next) return 9;
    return Detail::live==0 ? 42 : 7;
}
