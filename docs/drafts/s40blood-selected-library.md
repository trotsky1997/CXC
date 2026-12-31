# S40blood B0 · Linux Native 标准库定向回归

[测试入口](../../dev/tests/native_s40blood_library_cli.py) 只使用已安装的 `freestanding-runtime`。在 Linux x86-64 环境从 CXC 根目录执行以下命令。输出目录必须尚未创建。若使用隔离执行器，追加 `--runner /absolute/runner`，并在执行环境中按原绝对路径提供源码、编译器、SDK 和可写的测试目录。

```sh
python3 dev/tests/native_s40blood_library_cli.py --compiler "$CXC" --directory "$WORK/library"
```

测试将指定的安装头与源码逐字节比较，核对真实依赖、ELF 对象、原生链接证明和退出码。七个程序均应返回 42。前三类运行时接口还会检查关键未定义符号及其对应的静态归档选择。

| 程序 | 验证范围 |
|---|---|
| `synchronized` | 同一翻译单元先引入 `<latch>`，再引入 `<any>`。实际工作线程发布整数、函数指针和任意值，等待方在 join 前读取已发布数据。 |
| `exclusive` | 在新目录独占创建文件，重开时保留含 NUL 的原始字节，拒绝追加模式及悬空符号链接。验证读写模式、64 位定位、改名成功和缺失源路径的错误码。 |
| `features` | 独立从 `<ios>` 读取特性宏，核对目标字节序、时间字面量、`domain_error` 消息与基类捕获。使用默认随机源和支持的两个令牌，拒绝内嵌 NUL 的无效令牌。随机样本允许相等。 |
| `pointers` | 原子对象指针和函数指针的读写、交换、强比较交换成功与失败，以及弱比较失败的期望值回写。 |
| `containers` | 四参数和五参数区间相等、不同容量的布尔向量、花括号键删除、显式构造的集合键、散列表交换后的迭代器归属和元素地址。 |
| `placement` | 在满足 64 字节对齐的调用方存储中构造对象并结束其生命周期。 |
| `version20` | C++20 的 `<version>` 不声明 C++23 独占创建特性。C++23 下 `exclusive` 在加载 `<fstream>` 前验证该宏。 |

三个编译反例验证原子对象和随机设备不可复制，以及当前所选 SDK 对超对齐的 nothrow 数组分配显式拒绝。后者是当前分配器的能力边界。每项必须在真实调用文件报告已删除函数，且不发布对象。

在默认 Native ABI 下，早期候选的 `<latch>` 会因 `std::terminate` 声明缺失而编译失败。更新 `<exception>`、`<any>` 后，七个程序和三个拒例在断网容器通过，不需要声明系统 ABI 或链接宿主库。
