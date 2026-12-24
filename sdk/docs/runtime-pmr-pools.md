# 自有 PMR pool resources

freestanding `<memory_resource>` 和 `import std` 新增自有 std::pmr::pool_options、unsynchronized_pool_resource、synchronized_pool_resource。实现为 `sdk/runtime/include/cx/pmr_pool.hpp`，由既有 memory_resource.hpp 接入；标准 overlay 的 hosted 分支继续使用宿主标准库。所有实际存储和内部元数据都向构造时指定的 upstream resource 分配，不引入外部分配器。

## 选项与分配

当前实现以二次幂 block size classes 管理普通请求，最小 stride 容纳 free-list 节点并满足 max_align_t 对齐。largest_required_pool_block 的实现上限为 4096 bytes，max_blocks_per_chunk 上限为 64；零值或超出上限使用该上限，较小的 block threshold 向 size class 上取整。options() 返回实际归一化值。

每个 size class 拥有自己的 chunk 链与空闲链。第一次补充一个 block，后续补充数倍增直到选项上限；归还普通 block 不调用 upstream deallocate，而是供下一次分配复用。相邻的适配请求可以共用同一 size class。

超过当前 threshold 或 alignment 大于 max_align_t 的请求使用独立 upstream 分配。独立块包含原始 upstream bytes/alignment 和返回地址记录，保证用户返回地址满足过对齐，deallocate 时可精确归还最初的 raw allocation。当前 profile 不为过对齐的小请求建立单独 size class。

## Release 与同步

release 归还全部独立块、chunk 和 size-class 元数据，包含尚未逐个 deallocate 的 raw blocks。析构执行同样释放。release 后可再次分配，size classes 与增长从初始状态重建；它释放 storage，不代替调用者析构存储中的对象。

unsynchronized_pool_resource 不增加锁，调用者负责避免并发访问。synchronized_pool_resource 用一个自有 native mutex 串行 allocate、deallocate 和 release；允许一个线程分配、另一个线程归还。同一资源的并发 release 也通过该门串行。客户端仍须在 bulk release 前结束对会失效 storage 的使用。

没有 per-thread pools、无锁链表或性能调优。upstream_resource 与 options 在构造后不变；资源对象借用 upstream，不管理其寿命。资源相等只对同一对象成立。

## 失败边界

空 upstream、metadata/大小算术溢出和空资源分配沿既有 PMR profile 终止；upstream 的普通分配异常在当前调用线程传播。同步 wrapper 的 lock_guard 会随异常展开释放内部 mutex。deallocate 调用者须传入匹配的 bytes/alignment，不能重复归还或在 release 后再归还旧块。

## 测试源码登记

以下源已接 sdk/tests/run.py，本批未编译或执行：

- pmr_pool_owned_unit.cpp / cxlib-pmr-pool-owned：块复用、不同适配请求、同时存活块独立性、options 归一化、vector allocator、release/析构、零字节和独立过大/过对齐路径。
- pmr_sync_pool_unit.cpp / cxlib-pmr-sync-pool：多个 native 线程并发分配、读取相邻线程的数据、跨线程归还、过对齐独立块，以及缓存 chunk 上的并发 release。
- runtime_pmr_pool_module_unit.cpp / cxlib-pmr-pool-module：import std、两种 pool、polymorphic_allocator、vector 和跨线程 delete_object。
- pmr_pool_error_guards.cpp / cxlib-pmr-pool-error-guards：空 upstream、null resource 和溢出入口。

测试复用 SDK 本地 pmr_test_resource.hpp 的原始分配参数记录。接口约定参考 [C++ draft pool resources](https://eel.is/c++draft/mem.res.pool.overview)、[pool_options](https://eel.is/c++draft/mem.res.pool.options) 和 [pool members](https://eel.is/c++draft/mem.res.pool.mem)。本文件描述功能源码和实现边界，不代表运行结果。
