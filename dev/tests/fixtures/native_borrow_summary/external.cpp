extern "C" int remote(const int&);
int main() {
    const int owner=42;
    return remote(owner);
}
