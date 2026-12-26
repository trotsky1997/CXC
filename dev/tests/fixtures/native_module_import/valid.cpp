import lane.editor;
int main() {
    module_sink();
    bool flag=module_flag(true);
    unsigned number=module_count(7u);
    if (!flag || number!=7u) return 3;
    return module_answer(42);
}
