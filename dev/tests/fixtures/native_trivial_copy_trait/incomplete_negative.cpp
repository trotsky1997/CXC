#include <type_traits>
struct Incomplete;
static_assert(!std::is_trivially_copyable<Incomplete>::value);
int main(){return 42;}
