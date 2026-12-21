// P4101R1
struct Type { decltype(^^int) value; };
constexpr Type tag{^^long};
static_assert(tag.value == ^^long);
int main(){ Type runtime{}; (void)runtime; }
