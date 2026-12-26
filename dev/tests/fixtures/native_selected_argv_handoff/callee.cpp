// SPDX-License-Identifier: Apache-2.0
int consume_argv(int argc,char** argv) {
    if (argc!=5 || argv==nullptr || argv[argc]!=nullptr) return 6;
    const char* expected[] = {"cxc", "--backend=native", "work dir/unit.cpp", "", "--target=linux"};
    for (int i=0;i<argc;++i) {
        if (argv[i]==nullptr) return 7;
        const char* actual=argv[i];
        const char* reference=expected[i];
        while (*reference!='\0') {
            if (*actual!=*reference) return 8;
            ++actual;
            ++reference;
        }
        if (*actual!='\0') return 9;
    }
    return 42;
}
