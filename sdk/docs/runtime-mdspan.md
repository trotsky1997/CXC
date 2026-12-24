# 自有 mdspan 初批多维视图

freestanding `<mdspan>` 与 `import std` 提供自有 extents、dextents、layout_right/left/stride::mapping、default_accessor 和 mdspan。源码分为 `sdk/runtime/include/cx/mdspan_extents.hpp`、`mdspan_layout.hpp`、`mdspan.hpp`。标准无后缀 overlay 保留 hosted include_next，cx/std.hpp/std.cppm 接入同一实现。本批是 C++23 核心 API 子集，SDK 当前 source cases 使用 C++29 模式。

## Extents

extents 仅存储动态维度，静态维度在类型中。支持全部动态、全部静态及混合 shape；可用动态维度数或总维度数构造，array/span 输入遵循相同规则。总维度输入会与静态值匹配，跨 extents 转换处理静态兼容性和 index_type 范围；窄化或动态转静态转换保留 explicit 语义。

当前 index_type 和构造/索引输入支持普通 integral 类型（不含 bool），不接受任意 integer-class wrapper。静态维度必须能由 index_type 表示；默认动态维度为零。rank 0 表示一个 scalar 索引空间，而非空空间。dextents<I,N> 生成 N 个动态维度，普通 integral CTAD 生成 size_t 的动态 extents。

## Mappings

layout_right 为最后一维连续，layout_left 为第一维连续。required_span_size、stride 和 offset 使用有边界算术；每个索引先处理非负、可表示和 extent 边界。支持同布局 extents 转换、rank<=1 的左右布局转换，以及 stride 与 canonical contiguous 布局的转换。不能以不匹配的 padded stride 转为连续布局。

layout_stride 支持正 stride 的 affine 布局；非空 domain 要求可按 stride 排列为互不重叠的索引区域。它支持 padding、转置等有序布局，不提供 broadcast/重叠或负 stride。required_span_size 为最大 offset 加一，可能大于逻辑 size；is_exhaustive 据此判断。默认 stride mapping 采用默认 layout_right 的 stride，包含空 shape 中可能为零的默认 stride；显式 stride 输入仍要求正值。

空 shape 先返回逻辑 size/span size 0，避免无用维度乘积溢出。连续布局的相同比较与转换不求无用 stride。若用户明确查询一个不可表示的 stride，该查询仍终止。rank 0 的 offset 为 0、size/span size 为 1。

## 借用视图与访问

mdspan 接受 data handle 与尺寸、extents 或 mapping，可同时指定 accessor。支持 C++23 多参数 operator[]、array/span 形式的多维索引；另提供 operator() 便利入口。raw pointer、单维 C array 和 shape/mapping 构造有 CTAD。支持 cv 安全转换，禁止 Derived[] 到 Base[] 的错误数组协变。

default_accessor 借用原始元素指针；也可显式使用自定义 accessor/handle/reference。视图提供 extent、stride、size、empty、mapping/accessor/data_handle 和布局属性观察，required_span_size 是向 mapping 的便利转发。复制、移动与 swap 不分配或析构底层元素，不延长借用数据的寿命。

默认 raw accessor 的物理 span 限于 PTRDIFF_MAX/sizeof(element_type)，非空视图要求非空 pointer；实际 buffer 长度仍是调用者保证的可访问范围。映射结果同时限于 index_type 和 size_t 的可表示范围。mdspan 不扁平化为 range，也不拥有数据。

## 错误与范围

非法静态 extent 在类实例化时诊断；负值、运行期静态不匹配、窄化、乘积/offset/span/stride 溢出、越界、alias stride 和无效 raw handle 在此 freestanding profile 下 std::terminate。不引入宿主异常类型。本批不提供 submdspan、padded layout policies 或后续 C++26 slicing/at 接口，也不推断任意自定义 mapping 的跨布局转换。

## 测试源码登记

以下 SDK source cases 已接 run.py，本批没有编译或执行：

- mdspan_extents_unit.cpp / cxlib-mdspan-extents：静态/动态混合、array/span、显式转换、CTAD、rank 0、constexpr 与约束。
- mdspan_layout_unit.cpp / cxlib-mdspan-layout：行列 offset、padding、mapping 转换、exhaustive、scalar、默认空 stride mapping 与零维度乘积。
- mdspan_view_unit.cpp / cxlib-mdspan-view：C++23 多参数索引、array/span、cv 转换、C array CTAD、custom accessor、swap、空/null 与借用对象寿命。
- runtime_mdspan_module_unit.cpp / cxlib-mdspan-module：import std 的 contiguous/stride view、标量与多维访问。
- mdspan_error_guards.cpp、mdspan_static_invalid.cpp / cxlib-mdspan-error-guards：静态拒绝、负值/窄化、span 溢出、索引与 stride、非 canonical 转换、空 handle 和不可表示 stride。

接口约定参考 [C++ draft extents](https://eel.is/c++draft/mdspan.extents)、[layout mappings](https://eel.is/c++draft/mdspan.layout)、[default_accessor](https://eel.is/c++draft/mdspan.accessor.default) 与 [mdspan](https://eel.is/c++draft/mdspan.mdspan)。此文记录功能源码和支持边界，不代表编译或运行结果。
