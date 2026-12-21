// P4466R2
namespace api {
inline namespace version { constexpr int read(){return 42;} }
using version::read;
}
static_assert(^^api::read == ^^api::version::read);
int main() { return api::read() != 42; }
