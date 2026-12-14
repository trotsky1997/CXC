// expect exit 0
// Each label in a run is an entry point, including a named goto target.
int choose(int x) {
    if (x < 0) goto middle;
    switch (x) {
        case 0: return 1;
        case 1: middle: default: case 2:
            x += 10;
        case 3:
            return x;
    }
}
int main() {
    return choose(-1) == 9 && choose(0) == 1 && choose(1) == 11 &&
           choose(2) == 12 && choose(3) == 3 && choose(4) == 14 ? 0 : 1;
}
