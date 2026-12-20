module;
#include <memory>
#include <vector>
export module cx.header;
export int test();
module :private;
int test() {
    return static_cast<int>(std::vector{1,2,3}.size());
}
