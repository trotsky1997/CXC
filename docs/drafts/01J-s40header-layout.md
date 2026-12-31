# S40header · CXC 后端与降低阶段的头依赖

## 改动边界

对照 S40blood 第 13 版 CXC 的 H0 输入表与 721 份 H1 包含轨迹，按改动前各头的消费者及对应源文件取并集，得到 176 个编译动作。对某条包含边单独做可达性分析只能帮助选择位置。一个头常常有多条路径，实际节省量以下面的二次编译为准。

- Wasm 对象使用字节、重定位、签名和函数记录。将原有的 `Signature` 原样放到 `wasm/mir.h`，由模块和对象共用。`value_type` 的声明保留原签名，直接引用已有 `lowir_model::Type` 的声明。只有实际解释该类型的 ABI 与编码器需要完整定义。`wasm/object.h` 对模块、程序和选项只声明引用。选项字段、编码和模块构造由读取它们的源文件直接包含相应头。
- `validate_function` 要读取具体模块的资源与签名。把它的声明与 `prepare_module` 和 `dump_function` 放在一起，六个私有消费者直接引用 `wasm/module.h`。删除只有这一条声明及模块包含的私有 `wasm/validation.h`，实现仍在 `validation.cpp`。独立快照中 `dev/src/wasm` 的物理头由 20 个变为 19 个。仓外若直接使用旧私有路径，需改用模块头。
- x86 汇编器通过原有寄存器表取得编码和条件码。`host_unwind.h` 只需要共享异常表以及 `UnwindFacts` 引用，读取字段的实现仍包含发射器。保留原来的编码与异常表布局。
- `ProgramLowering` 使用 `Program` 与 `DefinitionSink`，不需要文本输出器或函数构造器。`FunctionLowering` 持有函数构造器，单独包含其定义。清理链在深度不超过两个下界的较大者时为空。保留单次 `region_floor()` 求值及相同的无符号比较，四个实际使用算法的源文件补齐直接包含。没有改变清理顺序、异常开关或输出协议。

没有增加头文件、改动 SDK、复制标准类型声明或修改构建清单。按值存放缓存、编程接口继承构造器等仍需完整类型的路径继续保留。

## Mac 上的配对实测

在同一份源码快照中仅叠加本次 33 个私有实现文件的差异。按 `dev/frontend_source_sets.mk` 的 `FRONTEND_OBJ_BASENAMES_cppgm` 构建前后两套宿主 `cppgm`，共用未受影响的对象。宿主为 Apple Silicon、Apple Clang 21.0.0、GNU C++23、`-O0`。另按 SDK 安装器列出的 291 个核心与 freestanding 头，将各源文件逐字复制到独立包含目录，用两套 `cppgm` 交叉编译同一组 176 个 Linux x86-64 目标。352 份包含轨迹和依赖报告全部完整、成功，标准错误逐对相同。

| 来源 | 动作 | 展开词元，改前 | 展开词元，改后 | 减少 |
| --- | ---: | ---: | ---: | ---: |
| Wasm | 73 | 8,499,976 | 7,725,219 | 9.11% |
| Lower | 68 | 11,742,246 | 11,309,101 | 3.69% |
| Native | 30 | 3,559,079 | 3,071,117 | 13.71% |
| AArch64 | 2 | 249,450 | 211,982 | 15.02% |
| Driver | 2 | 633,621 | 624,004 | 1.52% |
| cppgm 入口 | 1 | 219,680 | 215,535 | 1.89% |
| 合计 | 176 | 24,904,052 | 23,156,958 | 7.02% |

164 个动作的词元减少。其余 12 个各增加 4 至 62 个词元，主要来自补齐的直接声明。单看 `native/asm/unwind_parser.cpp` 从 112,400 降至 60,232，`wasm/object_writer.cpp` 从 106,845 降至 75,304，`native/asm/vex_forms.cpp` 从 105,690 降至 75,163。包含搜索累计从 122,334 次降至 108,684 次，进入头文件从 24,599 次降至 22,018 次。按每个动作内唯一输入累计，字节数从 165,532,522 降至 153,505,099。宿主 Clang 的独立 `-E -P` 输出从 490,469,664 字节降至 447,656,086 字节，减少 8.73%。

上述口径只覆盖这批受影响动作。目录搜索、头文件内容字节、词元与磁盘读取分别计量。这里没有用这些比例推断编译时长、整图收益或正式 Linux SDK 双代自举结果。

## 一致性和已知差异

- 宿主 Clang 生成的 176 个对象中，170 个逐字一致，另外六个实例化了清理链内联判定。唯一的诊断差异是 `object_lowering.cpp` 中已有缩进警告随新增包含移动了两行。
- CXC 交叉生成的 176 个 ELF 对象中，34 个逐字一致，累计从 35,910,368 字节降至 35,672,008 字节。逐对象核对外部强定义 1,858 项和未定义引用 8,706 项，名称、绑定类别及所属单元一致。弱定义和内部常量随可见头变化。唯一改变长度的外部强定义是 `ProgramLowering::order_completed_definitions`。反汇编显示新代码先比较实际虚表入口，命中基类的 `DefinitionSink::reorder` 时可直接调用，否则仍通过虚表调用覆盖函数。
- 两个宿主编译器在 `-O0` 和 `-O2` 的 51 项调用上结果相同。比较 Linux LowIR、ELF、Apple ARM64 对象、Wasm 对象与完整模块的字节，比较退出码和输出。Apple ARM64 实际执行共享构造返回和嵌套初始化清理，十次运行均返回 42。Node 执行 PA37 的递归间接调用、循环内存和弱别名覆盖，分别得到 128 与 32、42、1。截断链接节后，生产入口拒绝输入且没有发布目标文件。
- 本地布局、LowIR 合同、内建表、脚手架用法与拼写审计通过。已有的异常审计、前端源集、文件限制、PA 归属和 IR 预期审计仍失败，改动前后各自的报告逐字相同，包括 PA34 的 10 份既有预期偏差。受影响文件的 clang-format 22 检查仍有原来的 3 个文件不符，诊断数量未增加。未运行全套 PA 验收。

## 复跑

在 CXC 根目录，以下命令用宿主编译器分别把七个头作为首个包含项编译，并读取编译器实际生成的依赖表。重新引入整套文本输出器、机器 IR 或后端选项等不必要依赖会失败。

```sh
python3 dev/tests/native_s40header_layout_cli.py --headers-cxx clang++
```

将 `BEFORE` 和 `AFTER` 指向两份宿主 `cppgm` 可执行文件。比较用例依赖 Node。Apple Silicon 上加 `--apple-arm64` 执行本机链接和运行，其他平台可省略该开关。

```sh
python3 dev/tests/native_s40header_layout_cli.py \
    --before "$BEFORE" --after "$AFTER" --apple-arm64
```

以下是独立对象测试和一个热点的实际轨迹命令。使用 Bash，`INCLUDE` 指向按安装清单准备的目标头目录，`OUT` 为独立工作目录。Mac 链接器使用 `-dead_strip`，在 ELF 宿主可使用函数分节和 `--gc-sections`。对象测试还覆盖损坏魔数、截断和签名不匹配。

```bash
mkdir -p "$OUT"
clang++ -std=gnu++23 -Idev/src dev/tests/native_thread_state_encoding_unit.cpp \
    dev/src/native/x86/assembler.cpp -o "$OUT/x86"
"$OUT/x86"
clang++ -std=gnu++23 -Idev/src -Wl,-dead_strip \
    dev/tests/native_s40header_wasm_layout_unit.cpp dev/src/support/unicode/utf8.cpp \
    dev/src/wasm/{bytes,encoder,mir_facts,validation,object_writer,object_validation,object_reader,object_constants,object_customs,object_elements,object_expression_validation,object_metadata,object_code}.cpp \
    -o "$OUT/wasm"
"$OUT/wasm"
cd dev
"$AFTER" --target=linux -std=c++29 -nostdinc -nostdinc++ -ffreestanding \
    -O0 -fno-strict-aliasing -Isrc -I"$INCLUDE" -D__CXC__=100 -D__CXC_NATIVE__=1 \
    --dependency-facts="$OUT/writer.deps.json" --native-include-trace="$OUT/writer.trace.json" \
    -c src/wasm/object_writer.cpp -o "$OUT/writer.o"
```

配套宿主记录包中的 `consumers.tsv` 给出全部 H0 动作编号与源文件名，`cross-result.json` 记录每组实测。解压后在其根目录运行 `python3 verify.py` 可离线复核轨迹、依赖报告与汇总。包内保留对象摘要，原对象未随精简记录分发。
