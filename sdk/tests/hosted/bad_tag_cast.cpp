#include <memory>
constexpr std::pointer_tag_pair<int*,2> p(nullptr,3);
constexpr int* forged = reinterpret_cast<int*>(3);
