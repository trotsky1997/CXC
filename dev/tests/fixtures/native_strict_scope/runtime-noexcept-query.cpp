int promised() noexcept;
int uncertain();
int main() {
    bool yes = noexcept(promised());
    bool no = noexcept(uncertain());
    if (yes && !no) return 42;
    return 1;
}
