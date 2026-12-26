import lane.editor;
extern "C" int module_answer(int) noexcept { return 1; }
int main() { return module_answer(42); }
