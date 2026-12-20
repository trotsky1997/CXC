#include <memory>
using K = std::pointer_tag_pair<int*,2>;
constexpr K a;
constexpr K b(nullptr, 3);
static_assert(!a.pointer() && !a.tag());
static_assert(!b.pointer() && b.tag()==3);
int main() { return K::from_tagged(b.tagged_pointer()) != b; }
