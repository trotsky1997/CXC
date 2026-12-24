typedef int (*transform)(int, void*);
struct operations { transform apply; };
int add_context(int value, void* context) { return value + *(int*)context; }
int twice(int value, void* context) { (void)context; return value * 2; }
struct operations table[2] = {{add_context}, {twice}};
int invoke(transform function, int value, void* context) { return function(value, context); }
int main(void) {
    int bias = 2;
    transform selected = table[0].apply;
    return invoke(selected, 40, &bias) == 42 && invoke(table[1].apply, 21, &bias) == 42 ? 42 : 1;
}
