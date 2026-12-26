#include <type_traits>
#include <string>
static_assert(std::is_trivially_destructible<std::string>::value,"owning string requires destruction");
int main(){return 42;}
