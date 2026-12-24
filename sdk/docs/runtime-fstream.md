# 自有 native char 文件流

freestanding `<fstream>` 和 std 模块提供 `basic_filebuf<char>`、ifstream、ofstream 和 fstream，源码为 `sdk/runtime/include/cx/fstream.hpp`，标准 overlay 为 `sdk/libstdcxx/cxlib/fstream`。hosted 分支继续 include_next。组件复用已接入的 ios/streambuf/istream/ostream，无新增 cpp 运行库源。

filebuf 真正拥有一个自有 FILE，通过 cxlibc 的 fopen/fread/fwrite/fgetc/fputc/fflush/fclose 传输数据，定位使用 cx_fseek64/cx_ftell64，避免 Windows LLP64 下 long 截断。move 转移 FILE 与预读状态并清空源；move assignment 先关闭原来拥有的文件，swap 转移缓冲和打开模式。析构关闭仍拥有的文件，不借用宿主 FILE 或 CRT 文件 API。

普通 in/out/in|out/trunc/app/ate/binary 映射为实际 C 文件模式。纯 out 默认截断；in|out 保留已有内容；app 依赖自有 FILE 的 OS append 行为，即使先 seek 也仍在末尾写入；ate 仅在打开后定位末尾。非法 app|trunc、in|trunc、无方向和未知标志返回失败。基础 noreplace 支持 out 的独占创建以及 in|out|trunc 的独占创建，既有文件不会被覆盖；app 等其余组合明确失败。

basic_filebuf 使用一个字符的预读缓存。peek 后 tell 报告逻辑位置；切换为输出或 sync 时先归还尚未消费的预读字节，避免覆盖错误位置或丢失字符。读写共享文件位置。单字节 unget/相同字符 putback 通过 64 位定位实现；不承诺不同字符替换或不可定位流的任意回退。showmanyc 只报告已缓存字节，不尝试猜测文件或管道可用长度。

二进制 read/write 保留零、CR/LF 和高位字节。当前 text 模式也走相同的自有原始字节传输，不引入 Windows CRT 的换行转换。seek 支持大于 32 位的可表示 offset；只定位到文件末尾之后不写入时不会分配对应文件内容。flush 提交自有未缓冲 FILE 状态，不是磁盘 durability 操作。

ifstream/ofstream/fstream 绑定其自身 filebuf，提供 path 构造、open/close/is_open/rdbuf、move/swap 和已有 formatted/unformatted 流接口。open 失败置 failbit，成功 open 清除旧流状态；重复 open 不丢弃现有文件。close 即使同步失败也会释放 FILE，错误置 failbit。底层读错误通过原生 streambuf 错误通道进入 badbit，清洁 EOF 仍使用 eofbit/短读 failbit，避免把关闭或 OS 读取故障都当作正常文件结尾。

首批范围为 char 与标准 char_traits<char>，路径接受 const char*、自有 string 与自有 filesystem::path。Linux x86-64 使用现有 syscall FILE 路径；Windows64 沿现有 FILE 实现将 UTF-8 路径转换为 CreateFileW，filesystem::path 的原生宽路径由其 UTF-8 observer 接入此入口。流和缓冲保存 locale，formatted 读写消费 ctype/numpunct，详见 runtime-locale.md；文件内容仍按字节传输。宽字符文件流实例、codecvt 编码转换、原生 handle API、外部缓冲和复杂 putback 留待后续。并发操作同一 C++ 流对象由调用者串行化；未额外创建工作线程。

SDK source cases 已接 run.py，本批没有编译或执行：

- `fstream_binary_owned_unit.cpp`：真实字节往返、短读/EOF、peek/tell/sync、读写切换、seek 和无大文件写入的 64 位定位。
- `fstream_modes_owned_unit.cpp`：默认 truncate、preserve、append/ate、in|app、noreplace、非法模式、缺失路径和重复打开/重新打开。
- `fstream_move_owned_unit.cpp`：FILE/预读/gcount 随 move 转移，旧拥有资源关闭、filebuf swap、底层读错误和关闭缓冲状态。
- `runtime_fstream_module_unit.cpp`：实际 std 模块的文件创建、格式输出/输入、move 和定位。

这些文件操作测试源码使用 SDK case 的隔离工作目录，不代表本批已创建测试文件或运行这些操作。
