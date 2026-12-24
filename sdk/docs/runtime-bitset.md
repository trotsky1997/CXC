# 自有固定容量 bitset

freestanding `<bitset>` 与 `import std` 提供自有 `std::bitset<N>`。源码为 `sdk/runtime/include/cx/bitset.hpp`，无后缀 overlay 为 `sdk/libstdcxx/cxlib/bitset`，并已接入 `cx/std.hpp` 和 `std.cppm`。这是 header-only 组件，沿现有 runtime public-header/standard-overlay 装配入口安装；hosted 分支继续 `include_next <bitset>`。

每个对象拥有固定容量 uint64_t words，位操作本身不分配。word 数量用除法与余数计算，避免 N+63 的模板尺寸溢出。N=0 有内部占位 word，但没有逻辑位，不访问或修改该占位。非整 word 宽度的尾部补位始终为零，set/flip/左移等操作会收敛至 N 位。

提供 constexpr 默认与 unsigned long long 构造、复制/赋值、set/reset/flip 的整体和单个位形式、test、const 下标和可写 bit proxy、count/size/any/all/none、相等比较、逐位 AND/OR/XOR/NOT，以及赋值与非赋值移位。proxy 可复制、从 bool 或另一 proxy 赋值、转换 bool、取反和 flip；它借用原对象中的 word，不延长 bitset 寿命。位操作没有原子同步语义。

移位支持跨 word 与 word 内搬移。位数为 0 保持值，位数大于等于 N 清零；64 的倍数及 size_t 最大值不产生移位宽度为 64 的表达式。N=0 的 all 和 none 为 true，any 为 false，count/size 与整数转换为零，to_string 返回空字符串。

文本输入支持自有 basic_string、字符指针加可选长度及 direct basic_string_view。string/view 支持 position/count，字符按 traits::eq 与 zero/one 比较。取所选片段的前 min(N, selected_length) 个字符，最右一个所用字符对应 bit 0；其余高位为零。整个所选片段中非法字符都会进入错误路径，包括超过 N 的尾部字符和 N=0 的输入。zero 与 one 相等时，字符优先解释为 zero。显式指针长度不要求零终止；默认长度需要非空的零终止指针。direct view 是可用的便利入口，对应后续标准加入的形式，不把它描述为 C++23 已规定的构造重载。

to_ulong/to_ullong 根据目标类型的 numeric_limits::digits 判断是否可表示，支持高于目标宽度但全零的额外位。unsigned long 的宽度由当前目标 ABI 决定，未固定为 64。to_string 产生 N 个字符，bit N-1 在首位，bit 0 在末位，支持自有 string、wstring、u16string 等标准 traits/allocator 类型和自定义 zero/one。输出字符串独立拥有缓冲。自有 basic_string 当前不支持自定义 traits/allocator，该限制同样适用于对应 to_string 实例。

此 freestanding profile 用 std::terminate 处理越界位位置、非法文本、position 越过输入和整数转换溢出；它不依赖宿主 out_of_range/invalid_argument/overflow_error 的抛出路径。非法 constexpr 路径不能成为有效常量表达式。下标也主动处理越界前提。文本实际缓冲长度、proxy 的使用寿命仍由调用者保证。本批提供固定 bitset 的常用完整值操作，不扩展 iostream/locale 基础，也不宣称已经交付格式化流读写或所有周边标准特化。

SDK 单元测试源码与 `sdk/tests/run.py` 入口已登记，本批没有编译或执行：

- `bitset_fixed_unit.cpp` / `cxlib-bitset-fixed`：constexpr、N=0/1/63/64/65/127/128/129、尾部补位、proxy 别名、copy 独立性、bitwise 和原生 unsigned long 宽度。
- `bitset_shifts_unit.cpp` / `cxlib-bitset-shifts`：跨 word、0/64/边界/超宽/size_t 最大值移位，逐位语义与赋值形式。
- `bitset_text_unit.cpp` / `cxlib-bitset-text`：指针/非零终止 counted 输入、position/count/截取规则、string/view、宽字符、自定义 traits、相同 zero/one、字符串往返及独立所有权。
- `runtime_bitset_module_unit.cpp` / `cxlib-bitset-module`：std 模块的 constexpr 构造、proxy、字符串和多 word 路径。
- `bitset_error_guards.cpp` / `cxlib-bitset-error-guards`：所有位位置入口、两类整数溢出、文本位置/字符、超出有效 N 的非法字符和空指针长度推断。

构造规则参照 [C++ draft bitset constructors](https://eel.is/c++draft/bitset.cons)，值操作及转换参照 [bitset members](https://eel.is/c++draft/bitset.members)，非成员逐位运算参照 [bitset operators](https://eel.is/c++draft/bitset.operators)。本文记录功能源码与支持边界，不代表构建或测试结果。
