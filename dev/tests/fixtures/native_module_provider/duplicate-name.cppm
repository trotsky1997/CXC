export module lane.editor;
static int helper(int value) noexcept { return value; }
static unsigned helper(unsigned value) noexcept { return value; }
export extern "C" int answer(int value) noexcept { return helper(value); }
