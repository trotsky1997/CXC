#include <execution>
std::execution::task<int> invalid(){ co_return "x"; }
