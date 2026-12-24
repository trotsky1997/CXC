# 自有 native 内存流与标准字符流

freestanding `<iosfwd>`、`<ios>`、`<streambuf>`、`<ostream>`、`<istream>`、`<iostream>`、`<sstream>` 和基础 `<iomanip>` 已接自有实现，hosted 分支保持 include_next。对应源码在 `sdk/runtime/include/cx/iosfwd.hpp`、`ios.hpp`、`streambuf.hpp`、`ostream.hpp`、`istream.hpp`、`sstream.hpp`、`iostream.hpp`、`iomanip.hpp`。cx/std.hpp 与 std.cppm 公开同一套类型、对象和操纵器。全部为 header-only，无新增 cpp 包源。

## 存储、缓冲与状态

basic_streambuf 提供真实 get/put 指针区、sgetc/sbumpc/snextc/sgetn/sputc/sputn、putback/unget、in_avail、pubsync/pubsetbuf 和 seek 接口，可派生有限容量或其他输入输出缓冲。默认 bulk 方法逐字符调用实际缓冲入口，短传输返回实际数量。

ios_base/basic_ios 持有格式 flags、width、precision、fill、tie、rdbuf、iostate、exception mask 和自有 locale。默认 skipws/dec/precision 6。支持 clear/setstate/good/fail/eof/bad、显式 bool、copyfmt、rdbuf/tie 更换和基本格式操纵器。eofbit 本身不意味着 fail；无 rdbuf 的流保持 badbit。无异常原生 profile 的 exception mask 命中使用 std::terminate；启用 C++ exceptions 的消费者使用自有 ios_base::failure/io_errc/iostream_category，常规读写缓冲异常转为 badbit。完整原异常重抛行为仍在首批范围之外。

ios_base 的 `xalloc()` 用原子计数分配非负唯一索引；不同流的 `iword`/`pword` 槽独立、首次分别为零/空指针。扩容后原有值保留，返回的引用不能跨其他流操作保存。pword 本身不管理所指资源，调用者可用事件回调落实资源寿命。无效负索引或启用异常时的存储分配失败，经 basic_ios 设置 badbit；未要求抛出时返回可重置的零值后备引用。无异常 profile 的实际分配耗尽遵循既有分配器终止行为；xalloc 的有限 int 索引耗尽明确 terminate，不重复使用索引。

`register_callback` 按注册逆序派发 `imbue_event`、`erase_event` 和 `copyfmt_event`，允许重复注册。持有的不可变注册链使派发中的新注册从下一个事件开始生效；回调应不抛异常，异常启用时意外抛出被忽略并继续后续回调。imbue 先保存新 locale 再通知回调，basic_ios 随后通知实际缓冲。copyfmt 先向目标旧注册发送 erase_event，再复制 flags/width/precision/locale/fill/tie、扩展槽与注册链，向新注册发送 copyfmt_event，最后设置 exception mask。不复制 rdbuf 或 rdstate，自复制无事件。槽容器独立复制、pword 值浅复制；拥有指针资源的回调可在 copyfmt_event 中克隆资源，在 erase_event 中释放。移动把槽与注册交给目标，并释放目标先前关联资源；交换同时交换槽/注册而不发送事件。流销毁在扩展槽仍存活时发送 erase_event。

basic_stringbuf 实际拥有自有 basic_string，用独立 get/put 索引避免扩容后保存悬空字符指针。输入可观察已经初始化的全部字符，输出覆盖当前位置并在需要时扩展 high mark，支持含零字符的 count 读写和输入别名。in/out 模式限制对应方向；ate 只设置初始输出位置，app 在每次写入时定位尾部。seek 只允许已初始化范围及其末尾，非法或溢出 offset 返回 pos_type(-1)，不改变位置；同时定位 in/out 的 cur 请求失败。putback 对相同字符可回退，in|out 模式还允许改写前一个字符。

istringstream/ostringstream/stringstream 拥有各自 stringbuf，提供 str/view/rdbuf、move/swap 和正常数据访问。str() 返回拥有副本，rvalue str() 取走存储并将位置复位；view() 借用缓冲，后续修改可能使它失效。str(new_text) 重置读写位置但不清除流状态，调用者可显式 clear()。移动后 rdbuf 重新接到目标自己的缓冲，input gcount 与格式状态随目标移动；源保留可重新设置的空缓冲。

## 输入、输出和格式化

ostream 支持 put/write/flush、seekp/tellp、整数/bool/字符/C 字符串/自有 string/string_view、float/double 和指针插入。整数使用自有 to_chars，浮点复用既有自有 IEEE binary32/binary64 representation；支持进制、showbase/showpos/uppercase、width/fill/left/right/internal、boolalpha、fixed/scientific/defaultfloat/hexfloat、precision/showpoint 和 endl/ends/flush。width 在格式化字段后复位，短输出设置 badbit。

流缓冲传输已接 `ostream << streambuf*`、`istream >> streambuf*` 和 `istream::get(streambuf&, delimiter)`。它们逐 code unit 实际复制，包括内嵌零和空白；仅在目标接受字符后消费输入，有限缓冲短写保留输入的首个未传输字符。输入提取遇 EOF 设置 eofbit，get 保留分隔符并更新 gcount；streambuf 指针提取保持先前 gcount。输出的缓冲插入不应用或清除 width，也不修改输入流对象的状态。零字符传输设置 failbit；空输出源指针设置 badbit，空输入目标指针设置 failbit。部分传输后因目标拒绝字符停止时保留已复制前缀，按缓冲传输的 count 语义保持流状态；调用者可观察目标数量并继续处理后缀。自有缓冲的实际 IO 错误转换为 badbit。

istream 支持 get/peek/read/readsome/ignore/getline/putback/unget、gcount、seekg/tellg、ctype 空白跳过、整数/bool/字符、受数组大小约束的字符数组、自有 string 和 float/double 提取。整数支持显式进制、setbase(0) 前缀探测、符号与范围钳制；非法或溢出输入置 failbit。成功数字末尾遇 EOF 设置 eofbit；首个非数字、非分组字符保留。浮点输入提供普通十进制/e/E 指数与 0x/0X 十六进制尾数/p/P 十进制指数，前缀自动选择数值语法，hexfloat 操纵器不额外限制提取。十六进制转换直接使用自有 from_chars(chars_format::hex)，不会把十六进制 e/f 数字误当十进制指数。非法前缀、缺失数字/指数或范围错误置 failbit；溢出钳制为有限最大值，下溢保留转换器返回的有符号零/次正规值。numpunct 小数点、尾数整数部分分组和 boolalpha 名称接入同一提取路径；错误分组置 failbit，同时保留转换值。read 短读同时置 eofbit/failbit，get 与 getline 对分隔符的消费和 gcount 分开处理；free getline 不覆盖上次 unformatted gcount。

默认 locale 采用经典 ASCII 分类；自有 ctype/numpunct facet 已接入空白、widen/narrow、布尔名称、分组和小数点，不借用宿主 num_get/num_put。getloc/imbue/pubimbue 传播流 locale 并调用缓冲的虚拟 imbue hook，移动和交换保留 locale。普通 char 与 wchar_t 内存流均可使用，不宣称完整 locale 编码规则。long double 格式化入口明确删除；时间/货币格式化、标准宽终端对象和全部周边迭代器适配留待后续。自有 fstream 已另行接入，见 runtime-fstream.md。基础 iomanip 提供 setw/setfill/setprecision/setbase/setiosflags/resetiosflags 与自有 quoted。

`std::quoted` 由 `cx/quoted.hpp` 实现，经 `<iomanip>`、`cx/std.hpp` 和 `std` 模块公开。char/wchar_t 的 C 字符串、string 与 string_view 可输出；可变 string 可读取。输出对分隔符和转义字符添加转义，整个字段共同应用 width/fill/left/right/internal 并将 width 归零。string/string_view 保留内嵌零字符；空指针输出明确设置 badbit。代理借用源数据，存储代理时调用者须保持源存活。

quoted 输入尊重初始 skipws，分隔符内保留空白并处理转义；关闭分隔符被消费，后续字符保留。无开分隔符时回退到普通 string 提取并使用其 width。分隔读取不限制为 width 字符，保留原 width；任何退出路径均恢复原格式标志。缺关闭符或悬空转义设置 eofbit/failbit，保留已读内容；流缓冲/分配异常按现有 native 流约束映射 badbit。内容使用 code unit，不执行编码转换或 locale 规则转义。SDK 单测源码为 `special/quoted_owned_unit.cpp` 与 `special/runtime_quoted_module_unit.cpp`，登记 `cxlib-quoted-owned`/`cxlib-quoted-module`，未执行。

string_view 的原生插入已改接自有 __ostream_insert，不引用 vendor ostream extern 实例。新的 iosfwd 控制原生流前置声明；底层字符 traits/position 类型继续使用现有标准头基础，不创建宿主流运行时。

## 标准 char 终端入口

cin/cout/cerr/clog 使用自有 stdio_streambuf，延迟调用 cx_stdio_stdin/stdout/stderr resolver，读写通过既有自有 fgetc/fread/fputc/fwrite/fflush。缓冲不拥有、不关闭标准 FILE，也不使用宿主 FILE 布局。cin/cerr 关联 cout，cerr 启用 unitbuf。该入口按字节直接传输，没有另一套终端编码或后台线程。文件流类和文件系统操作另见 runtime-fstream.md、runtime-filesystem.md。

同一流对象的格式、位置及状态修改应由调用者串行化；没有宣称完整标准 iostream 的并发和 locale 同步范围。sync_with_stdio 保留先前设置的返回行为，实际字符路径始终使用自有无额外缓冲 stdio。

## SDK 测试源码

下列 source cases 已接 sdk/tests/run.py，本批没有编译或执行：

- `streambuf_owned_unit.cpp`：指针区、短传输、基础派生缓冲、tie/unitbuf 和状态。
- `sstream_owned_unit.cpp`：覆盖/扩展、get/put 独立位置、seek 边界、app/ate、putback、别名、view、move/swap 和取走存储。
- `ostream_format_owned_unit.cpp`：整数/浮点、进制/前缀、内部填充、width、文本与零字符、宽字符和操纵器。
- `istream_format_owned_unit.cpp`：数字范围、前缀、bool、保留尾字符、数组边界、宽文本、十进制浮点与非法指数。
- `istream_hex_owned_unit.cpp`、`runtime_istream_hex_module_unit.cpp`：十六进制尾数/指数、locale 分隔符、范围状态、符号零/次正规值及 hexfloat 输出后的重新提取。
- `stream_transfer_owned_unit.cpp`、`runtime_stream_transfer_module_unit.cpp`：二进制内容、短写后缀、分隔/gcount、空传输、宽字符和自有 ifstream.rdbuf() 正常读取链路。
- `istream_unformatted_owned_unit.cpp`：gcount、get/getline 区别、短读、EOF/clear/seek、putback 和 free getline。
- `iostream_stdio_owned_unit.cpp`：标准对象接线、重定向 rdbuf 和真实自有 FILE 读写入口。
- `runtime_streams_module_unit.cpp`：实际 std 模块的输出/提取、string streams 和标准 char 对象。
- `quoted_owned_unit.cpp`、`runtime_quoted_module_unit.cpp`：转义/自定义分隔符、二进制内容、宽字符、部分读取和正常头/模块入口。
- `ios_state_owned_unit.cpp`、`runtime_ios_state_module_unit.cpp`：扩展槽、回调逆序与延迟注册、copyfmt 状态、pword 资源克隆/释放和移动/交换。
- `streams_error_guards.cpp`：exception mask 与空 rdbuf 的原生错误边界。

本文记录源码支持范围，不代表构建或测试结果。
