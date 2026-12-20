#include <atomic>
#include <memory>
#include <cstdint>
struct Node { unsigned v; };
int main() {
    alignas(Node) std::byte space[sizeof(Node)];
    auto p = std::construct_at(reinterpret_cast<Node*>(space), Node{7});
    std::atomic<Node*> head{p};
    Node* slot = p;
    std::atomic_ref<Node*> ref{slot};
    Node* volatile published = p;
    auto bits = reinterpret_cast<std::uintptr_t>(p);
    std::destroy_at(p);
    auto q = std::construct_at(reinterpret_cast<Node*>(space), Node{41});
    Node* expected = head.load(std::memory_order_acquire);
    if (!head.compare_exchange_strong(expected, nullptr)) return 1;
    if (ref.exchange(q, std::memory_order_acq_rel)->v != 41 || published->v != 41) return 2;
    auto fresh = reinterpret_cast<Node*>(bits);
    fresh->v++;
    if (q->v != 42 || slot != q) return 3;
    std::destroy_at(q);
}
