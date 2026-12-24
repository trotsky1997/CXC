# 自有 PMR 资源与分配器

freestanding `<memory_resource>` 和 `import std` 公开自有 std::pmr::memory_resource、new_delete_resource、null_memory_resource、get_default_resource、set_default_resource、polymorphic_allocator<T=byte> 与 monotonic_buffer_resource。实现为 `sdk/runtime/include/cx/memory_resource.hpp`；标准无后缀 overlay 保留 hosted include_next 分支。cx/std.hpp 与 std.cppm 接同一组实体。

实现为头文件，复用现有自有 global new/delete、aligned new/delete 和线程安全 local-static ABI，不增加宿主 PMR 或 CRT 依赖。当前 SDK 以 C++29 构建；本批交付的是 C++17/20 PMR API 子集，不宣称已覆盖全部 PMR 类型。

## Resource 与默认资源

memory_resource 的公开 allocate/deallocate 转发虚拟资源接口；alignment 必须是非零的二次幂。new_delete_resource 使用当前 native global allocator，超过默认 new alignment 时调用 aligned new/delete，零字节分配仍返回可归还的非空 storage。null_memory_resource 的分配始终失败，deallocate 无动作。

两个标准资源是程序级单例，首次取得时各自通过 native global new 创建，并保留到程序结束，避免静态析构次序使资源提前失效。它们不通过 PMR 默认资源构造。默认 resource 指针以原子 acquire/exchange 访问；set_default_resource(nullptr) 恢复 new_delete_resource，返回旧指针。自定义默认资源是借用对象，调用者负责其寿命。

资源相等由对象身份或 do_is_equal 决定；polymorphic_allocator 的跨类型比较使用资源相等关系。资源对象不因 allocator 复制而被拥有或删除。

## Polymorphic allocator

polymorphic_allocator 提供 typed allocate/deallocate、allocate_bytes/deallocate_bytes、allocate_object/deallocate_object、new_object/delete_object、construct/destroy、resource 和 select_on_container_copy_construction。字节数乘法在调用 resource 前处理溢出。复制构造与跨类型转换保留 resource；复制赋值删除，容器 copy-construction 的选择返回当时的默认 resource，不传播源 allocator。

construct 复用 SDK 标准头中的 uses-allocator construction 机制，包含 leading/trailing allocator 和 pair piecewise 构造。new_object 用本地 allocation guard 保证构造异常展开时归还已分配 storage；对象析构由 delete_object 或调用者执行。代码不使用宿主 memory_resource 实现。

测试源码还包含 vector 与 basic_string 的显式 polymorphic_allocator，以及嵌套 string 的 allocator 传递。资源可用于遵循标准 allocator_traits 的容器；本批不补所有 pmr 容器别名，也不改变现有自有容器的 allocator 限制。

## Monotonic buffer

monotonic_buffer_resource 支持默认 upstream、显式 upstream、初始增长大小与外部缓冲构造。外部缓冲可不预先满足请求对齐；分配通过安全余量计算在其可用范围中前进。零字节请求内部消耗至少一字节。

空间不足时向 upstream 申请新块，块内保存上一块、原始请求 bytes 与 alignment；上游请求对齐同时满足块头与用户请求。分配 hint 使用倍增策略，算术溢出走明确失败入口。单对象 deallocate 不回收空间；release 与析构按记录向 upstream 成对归还全部块，并恢复构造时的外部 cursor、可用大小和初始增长 hint。外部缓冲从不传给 upstream deallocate。

release 释放 storage，不代替调用者析构已构造对象；容器或对象应先结束使用。本资源不提供同步，跨线程共享时由调用者协调；program-wide new/delete resource 与默认指针管理按其既有 native 线程机制工作。

## Freestanding 失败边界

本 SDK 的 global new 耗尽已采用 new_handler 后终止的边界。PMR 的 null resource、无效 alignment、空资源指针、无效初始大小、字节数溢出和错误的非空 buffer 声明调用 std::terminate；不借宿主 bad_alloc/unwinder。自定义 do_allocate 的普通构造/异常行为留在调用线程，new_object guard 在可用异常展开路径归还 storage。资源 deallocate 的调用者仍须提供匹配的原始 bytes/alignment。

pool_options、synchronized_pool_resource 与 unsynchronized_pool_resource 已接入同一公开头，具体池化/同步边界和测试源码见 [runtime-pmr-pools.md](runtime-pmr-pools.md)。未做性能优化。

## 测试源码登记

以下 source cases 已接 sdk/tests/run.py，本批未编译或执行：

- memory_resource_owned_unit.cpp / cxlib-memory-resource-owned：单例、零字节、过对齐、精确 deallocate 参数、资源相等与默认指针并发 get/set。
- polymorphic_allocator_owned_unit.cpp / cxlib-polymorphic-allocator-owned：typed/byte/object API、过对齐、leading/trailing/pair allocator-aware 构造、对象析构和 copy-construction 选择。
- monotonic_resource_owned_unit.cpp / cxlib-monotonic-resource-owned：未对齐外部缓冲、upstream 增长、无动作 deallocate、release/析构成对归还、重置复用与零大小外部缓冲。
- pmr_containers_unit.cpp / cxlib-pmr-containers：vector/basic_string、不同 resource 的复制和移动，以及嵌套 string 的 allocator 传递。
- runtime_pmr_module_unit.cpp / cxlib-pmr-module：import std 的 arena、allocator、vector 和对象 API。
- pmr_error_guards.cpp / cxlib-pmr-error-guards：null resource、alignment、溢出、空 upstream/allocator、无效初始 buffer、固定外部缓冲耗尽。

pmr_test_resource.hpp 是 SDK 本地计数资源 fixture，记录原始分配参数以供这些测试源码使用。接口约定参考 [C++ draft memory resources](https://eel.is/c++draft/mem.res)、[polymorphic_allocator](https://eel.is/c++draft/mem.poly.allocator.class) 和 [monotonic buffer resource](https://eel.is/c++draft/mem.res.monotonic.buffer)。本文件记录源码与子集边界，不代表运行结果。
