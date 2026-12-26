export module lane.editor;
int helper(int value) noexcept { return value; }
export extern "C" int answer(int value) noexcept { return helper(value); }
