#ifdef __cplusplus
#error explicit -std=cXX must enter the actual C frontend
#endif
int add(int left, int right) { return left + right; }
double amplify(double value) { return value * 2.0; }
int main(void) { return 0; }
