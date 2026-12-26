export module lane.editor;
static int helper(int value) noexcept { return value; }
export extern "C" int module_answer(int value) noexcept { return helper(value); }
export {
extern "C" bool module_flag(bool value) noexcept { return value; }
}
export extern "C" unsigned module_count(unsigned value) noexcept { return value; }
export extern "C" void module_sink() noexcept {}
module : private;
static int hidden(int value) noexcept { return value; }
