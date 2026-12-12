// A lambda in a requires-expression whose parameter type becomes void is an
// invalid substitution: the requirement is false.
template<class T> concept Callable = requires { [](T value) {}; };
static_assert(!Callable<void>, "");
static_assert(Callable<int>, "");
int main() { return Callable<void> + 2 * !Callable<int>; }
