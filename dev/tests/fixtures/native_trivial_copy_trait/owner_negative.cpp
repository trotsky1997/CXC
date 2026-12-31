#include <type_traits>
#include <string>
static_assert(std::is_trivially_copyable<std::string>::value,"owning string must not enter bitwise storage");
int main(){return 42;}
