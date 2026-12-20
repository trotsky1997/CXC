#include <atomic>
static_assert([]{std::atomic<int> i{4};i.wait(4);return true;}());
