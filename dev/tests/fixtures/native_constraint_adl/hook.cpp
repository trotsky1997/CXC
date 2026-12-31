// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <concepts>
namespace model {
template<class C,class T>
concept leaf_codec_for = requires { { C::read() } -> std::same_as<int>; };
template<class T>
concept adl_leaf_codec = requires {
    cx_leaf_codec(std::type_identity<T>{});
} && leaf_codec_for<std::remove_cvref_t<decltype(cx_leaf_codec(std::type_identity<T>{}))>, T>;
template<class T> struct leaf_codec {};
template<class T> concept custom_leaf = adl_leaf_codec<T> || leaf_codec_for<leaf_codec<T>, T>;
template<custom_leaf T> struct resolve_leaf_codec {using type = leaf_codec<T>;};
template<adl_leaf_codec T> struct resolve_leaf_codec<T> {
    using type = std::remove_cvref_t<decltype(cx_leaf_codec(std::type_identity<T>{}))>;
};
template<custom_leaf T> using resolved_leaf_codec = typename resolve_leaf_codec<T>::type;
}
namespace app {
struct Tag {};
struct NoTag {};
struct TagCodec { static constexpr int read(){ return 42; } };
constexpr TagCodec cx_leaf_codec(std::type_identity<Tag>) { return {}; }
}
static_assert(model::adl_leaf_codec<app::Tag>);
static_assert(!model::adl_leaf_codec<app::NoTag>);
static_assert(std::is_same_v<model::resolved_leaf_codec<app::Tag>,app::TagCodec>);
int main() { return model::resolved_leaf_codec<app::Tag>::read(); }
