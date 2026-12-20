#define _GLIBCXX_ASSERTIONS 1
#include <memory>
#include <iterator>
#include <ranges>
#include <stacktrace>
static_assert([]{int a=1; return std::ranges::subrange(&a,&a).front()==1;}());
