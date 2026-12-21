#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

static_assert(__cpp_lib_optional >= 202506L);
static_assert(!std::is_constructible_v<std::optional<const int&>, int>);

struct Item {
    int code;
    void operator&() = delete;
};

constexpr bool exercise(int input) {
    using R = std::optional<Item&>;
    Item first{input}, second{input+1};
    R r(first);
    R snapshot = r;
    if (std::addressof(r.emplace(second)) != std::addressof(second)) return false;
    r->code += 4;
    if (snapshot->code != input || second.code != input+5) return false;
    auto old = std::exchange(r, std::nullopt);
    if (r || !old || std::addressof(*old) != std::addressof(second)) return false;
    r.swap(snapshot);
    if (!r || snapshot || std::addressof(*r) != std::addressof(first)) return false;
    std::swap(old, r);
    if (std::addressof(*old) != std::addressof(first)) return false;
    old.reset();
    return !old && std::addressof(*r) == std::addressof(second);
}

static_assert(exercise(12));
int main(int argc, char**) { return !exercise(argc); }
