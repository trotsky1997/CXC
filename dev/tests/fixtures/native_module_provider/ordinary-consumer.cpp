// Deliberately ordinary C-linkage declarations, not a module importer.
extern "C" int module_answer(int) noexcept;
extern "C" bool module_flag(bool) noexcept;
extern "C" unsigned module_count(unsigned) noexcept;
extern "C" void module_sink() noexcept;
int main() {
    module_sink();
    if (!module_flag(true) || module_count(7U) != 7U) return 1;
    return module_answer(42);
}
