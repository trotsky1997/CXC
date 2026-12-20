#define _GLIBCXX_ASSERTIONS 1
#include <memory>
#include <iterator>
#include <ranges>
#include <stacktrace>
static_assert([]{
    auto a=std::make_shared<int[]>(2,9);
    std::shared_ptr<int[]> b(a,a.get()+1);
    return b[-1]==9;
}());
