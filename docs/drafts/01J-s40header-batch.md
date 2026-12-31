# S40header · 独立编译和分析共享头前缀

`--native-header-batch=DIR` 接受同一组选项下的普通 Linux x86-64 CPU C++ 源文件。目录必须是新的绝对路径。`-c` 为每行生成 `N.o`、`N.deps.json`、`N.diagnostics.json`。`-fsyntax-only` 生成 `N.analysis.json`。序号从 0 开始，与命令行一致。等待进程成功退出和 `batch.json` 发布后再读取结果。中断或失败时换新目录重试。

在 Linux 使用已安装的 freestanding-runtime SDK，令 `OUT` 为新的绝对路径，`A` 和 `B` 为两个源文件的绝对路径。

```bash
base=("$SDK/bin/cxc" --backend=native --target=linux --compile-device=cpu
      -std=c++29 --sysroot="$SDK/sysroot" --sdk-component=freestanding-runtime
      -ffreestanding -nostdinc -nostdinc++ -O0)
"${base[@]}" --native-header-batch="$OUT-objects" -c "$A" "$B"
"${base[@]}" --native-header-batch="$OUT-checks" -fsyntax-only "$A" "$B"
```

## 共享边界

每批至多 256 行。按源文件父目录和首条字面包含指令分组。最多检查 8 KiB、64 条指令，空行与 `//` 行计入公共字节。使用各源完全相同的完整指令前缀。实际预处理器处理每条指令。只有从最后一个公共头实际返回，解析器已有完整声明，且未观察到基文件名、时钟或嵌入资源等影响时，才尝试共享。保护宏跳过最后一项时，不能借下一条私有指令建立检查点。

单线程驱动用进程写时复制隔离每一行。主文件按物理输入打开，逐字确认前缀，在新文件上恢复词法位置。宏、查询、实例化和诊断不回流。重定位失败时从头处理该行。父进程在所有组结束后核对共同和各行单独访问的输入，包括设备、inode、大小、内容摘要及未命中位置。每份临时记录绑定对应源路径。所有行成功且输入仍一致时才发布结果，最后发布收据。多文件发布没有文件系统原子快照，使用前仍要核对收据和工作区。

## 同一上下文的分析完成记录

`--native-analysis-completion` 配合 `-fsyntax-only` 和 `--native-analysis-facts=FILE` 或批次选项，在原有 v1 记录外标注成功完成以及输入是否具备复核条件。该开关限普通 C++29、已安装 SDK、单一分析输出。观察本身保留 `reusable=false`，输入仍为 `cacheable=false`。调用方必须另行验证工具、SDK、命令、环境、全部输入及未命中、实物及可信摘要。时间相关输入与资源嵌入不具备资格。不得用抽样结果推断接口等价。

模块另见[查询观察](01J-s40header-queries.md)和[双轮复查](01J-s40header-recheck.md)。批次不覆盖模块、Strict、GPU 或链接。

## 定向复验

```bash
for case in batch batch_race completion; do
    python3 -B "dev/tests/native_s40header_${case}_cli.py" \
      --compiler "$SDK/bin/cxc" --directory "$OUT-$case"
done
```

检查独立动作的对象与记录、宏隔离、连续包含、保护跳过、同名遮蔽、隐藏目录、完成记录、失败回滚。另在一组已结束且后一组仍在执行时修改四种输入，覆盖编译与分析共八种情况。
