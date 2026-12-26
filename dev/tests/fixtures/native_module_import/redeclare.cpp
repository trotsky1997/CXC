import lane.editor;
extern "C" int module_answer(int) noexcept;
int main() { return module_answer(42); }
