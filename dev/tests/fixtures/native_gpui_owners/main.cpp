// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

namespace {
struct Node : std::enable_shared_from_this<Node> {
    int value = 23;
};
struct Offset { int offset = 42; };
struct Derived : Offset, Node {};
struct Private : private std::enable_shared_from_this<Private> {
    bool unbound() const { return weak_from_this().expired(); }
};
struct Context {
    std::function<void(std::string)> callback;
    explicit Context(std::function<void(std::string)> fn) : callback(std::move(fn)) {}
};

int ownership() {
    Node raw;
    try { (void)raw.shared_from_this(); return 1; }
    catch (const std::bad_weak_ptr&) {}
    auto ptr = std::make_shared<Node>();
    if (ptr->weak_from_this().expired()) return 2;
    auto owned = ptr->shared_from_this();
    if (owned.use_count() != 2 || owned.get() != ptr.get()) return 3;
    auto weak = ptr->weak_from_this();
    ptr.reset();
    owned.reset();
    if (!weak.expired()) return 4;
    std::shared_ptr<Node> direct(new Node);
    if (direct->shared_from_this().get() != direct.get()) return 5;
    auto derived = std::make_shared<Derived>();
    const Node& base = *derived;
    if (base.weak_from_this().expired() || base.shared_from_this().get() != &base) return 6;
    auto hidden = std::make_shared<Private>();
    if (!hidden->unbound()) return 7;
    Node copied(*direct);
    if (!copied.weak_from_this().expired()) return 8;
    *direct = copied;
    if (direct->shared_from_this().get() != direct.get()) return 9;
    std::shared_ptr<Node> alias(direct, &raw);
    if (!raw.weak_from_this().expired()) return 10;
    std::unordered_map<unsigned long, std::shared_ptr<const Node>> owners;
    const unsigned long key = 81;
    auto* initial = direct.get();
    auto first = owners.insert_or_assign(key, std::move(direct));
    if (!first.second || direct || first.first->second.get() != initial) return 11;
    auto* node = &*first.first;
    auto replacement = std::make_shared<Node>();
    replacement->value = 99;
    auto changed = owners.insert_or_assign(81ul, std::move(replacement));
    if (changed.second || replacement || &*changed.first != node) return 12;
    if (changed.first->second->value != 99 || owners.size() != 1) return 13;
    return 0;
}

int callback() {
    int calls = 0;
    Context context([&](std::string key) { if (key == "x") ++calls; });
    std::function<void()> notify = [context] { context.callback("x"); };
    notify();
    return calls == 1 ? 0 : 15;
}

int search() {
    const char text[] = "AaAB";
    const unsigned char pattern[] = {'a', 'a', 'b'};
    auto fold = [](char x, unsigned char y) { return (x | 32) == y; };
    if (std::search(text, text+4, pattern, pattern+3, fold) != text+1) return 16;
    if (std::search(text, text+3, pattern, pattern+3, fold) != text+3) return 17;
    if (std::search(text, text+4, pattern, pattern) != text) return 18;
    if (std::search(text, text, pattern, pattern+3) != text) return 19;
    return 0;
}

int codec() {
    static_assert(MB_CUR_MAX == 4);
    const char bytes[] = "\xf0\x9f\x99\x82";
    std::mbstate_t state{};
    wchar_t scalar{};
    if (!std::mbsinit(&state)) return 20;
    if (std::mbrtowc(&scalar, bytes, 2, &state) != static_cast<std::size_t>(-2)) return 21;
    if (std::mbsinit(&state) || std::mbrtowc(&scalar, bytes+2, 2, &state) != 2) return 22;
    if (scalar != 0x1f642 || !std::mbsinit(&state)) return 23;
    char converted[4]{};
    if (std::wcrtomb(converted, scalar, &state) != 4) return 24;
    for (int i=0; i<4; ++i) if (bytes[i] != converted[i]) return 25;
    if (std::mbrlen(bytes, 4, &state) != 4 || std::mbrtowc(&scalar, "", 1, &state) != 0) return 26;
    if (std::mbrtowc(&scalar, "\xff", 1, &state) != static_cast<std::size_t>(-1)) return 27;
    return 0;
}
}

int main() {
    if (int rc = ownership()) return rc;
    if (int rc = callback()) return rc;
    if (int rc = search()) return rc;
    if (int rc = codec()) return rc;
    std::deque<Node> history;
    for (int n=0; n<400; ++n) history.emplace_back().value = n;
    for (int n=0; n<130; ++n) history.pop_front();
    history.emplace_front().value = 129;
    int expected = 399;
    for (auto it=history.rbegin(); it!=history.rend(); ++it) {
        if (it->value != expected--) return 28;
        ++it->value;
    }
    const auto& view = history;
    if (view.rbegin()->value != 400 || view.crend() - view.crbegin() != 271) return 29;
    return 42;
}
