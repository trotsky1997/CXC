#ifdef __cplusplus
#error cxc --interpret .c must select native C
#endif
#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202000L
#error an unspecified C interpretation dialect defaults to C23
#endif
int main(void) {
    int total = 0;
    for (int i = 0; i < 7; ++i) total += 6;
    return total;
}
