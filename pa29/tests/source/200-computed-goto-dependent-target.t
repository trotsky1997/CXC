// A computed goto whose target has a dependent type is checked where its
// template is instantiated.
template<class Target> int dependent_dispatch(int opcode) {
    static const void *table[] = { &&first, &&second };
    Target target = table[opcode];
    goto *target;
first: return 5;
second: return 9;
}
extern "C" int computed_dependent(int opcode) { return dependent_dispatch<const void *>(opcode); }
