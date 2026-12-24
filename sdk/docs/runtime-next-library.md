# 新增 native 数值、回调与拥有类型接线

本批将已经落盘的八个头接入实际标准入口和 std 模块：`complex.hpp`、`random_engines.hpp`、`random_distributions.hpp`、`function_ref.hpp`、`copyable_function.hpp`、`generator.hpp`、`indirect.hpp`、`valarray.hpp`。标准无后缀 complex/generator/valarray 已存在，新增 random overlay；functional 公开 function_ref/copyable_function，memory 公开 indirect。hosted 分支继续选择宿主标准头，native 分支选择这些自有实现。全部为 header-only，不新增运行库 cpp 清单。

complex 提供实虚部、普通算术、共轭/norm/abs/arg/polar/proj 和 exp/log/sqrt/sin/cos/tan 的初批求值。数值求值依赖已有 native float/double 数学范围；sin/cos 的双曲部分以现有 exp 计算，没有引入宿主 sinh/cosh 依赖。long double 的基本存储与代数可表达，但本批不宣称其超越函数 ABI、完整特殊值/分支切割规则或正确舍入。

random 提供 seed_seq、linear_congruential_engine、mersenne_twister_engine、minstd_rand0/minstd_rand、mt19937/mt19937_64，default_random_engine 选择 minstd_rand0；分布包括 uniform_int、uniform_real、bernoulli 和 normal。分布按目标位宽组合引擎输出，窄引擎可构造宽整数；真实数与 Bernoulli 使用实际选取位数归一化，避免 64 位引擎提取 53 位后仍除以 2^64 的错误范围。浮点分布限定当前 native float/double 数学 ABI；没有新增 random_device 或其余分布族。

function_ref 仅借用 callable lvalue 或复制函数指针，支持普通/const/noexcept 四种签名，不延长 callable 寿命，不提供 compile-time nontype 绑定。copyable_function 真正拥有、复制和释放 callable，支持普通/const/noexcept 四种签名，以及空状态、nullptr 赋值、swap；reset 是本地便利接口。ref-qualified 等其余签名和所有高级构造形式留待后续，未声明它们已完成。

generator 拥有一个 coroutine frame，提供单遍惰性迭代、引用 yield、value yield、move 和 frame 清理。重复 begin 在无异常 profile 下 terminate；unhandled_exception 也提供明确的无异常路径。递归 elements_of、allocator customization 和完整 view 适配不在本批范围。

indirect 通过自有 allocator 拥有一个独立 T，copy 深复制、move 转移指针且源为空，const 访问传播 const。构造使用原始分配 guard，适用于无异常配置；提供标准 allocator_type/get_allocator 和 valueless_after_move 观察。当前模板仅 T，nullable/reset/emplace/get/bool 是此 profile 的具体扩展，不宣称完整 C++26 allocator 模板及比较接口。

valarray 提供 arithmetic 元素的拥有连续存储、实际 bool 结果数组、逐元素算术/比较、sum/min/max、shift/cshift/apply 和 slice 描述。slice 索引返回独立副本，未提供可写 slice proxy、gslice/mask/indirect selectors 或全部数学重载。

## 测试源码入口

SDK run.py 已登记以下 native source cases，并按现有源文件的真实位置使用绝对 source 参数，未复制或生成基准：

- `sdk/tests/complex_owned_unit.cpp` / cxlib-complex-owned。
- `sdk/tests/random_engines_owned_unit.cpp` / cxlib-random-engines-owned。
- `sdk/tests/random_distributions_owned_unit.cpp` / cxlib-random-distributions-owned，补有窄引擎到 uint64、64 位引擎实数上半区及 Bernoulli 半概率的确定输入案例。
- `sdk/tests/function_ref_owned_unit.cpp` / cxlib-function-ref-owned。
- `sdk/tests/copyable_function_owned_unit.cpp` / cxlib-copyable-function-owned。
- `sdk/tests/generator_owned_unit.cpp` / cxlib-generator-owned。
- 新增 `sdk/tests/indirect_owned_unit.cpp` / cxlib-indirect-owned，包含深复制、源 valueless、重新拥有、不可移动 T、vector 消费、对齐和条件异常源码。
- `sdk/tests/valarray_owned_unit.cpp` / cxlib-valarray-owned。
- 新增 `sdk/tests/special/runtime_next_library_module_unit.cpp` / cxlib-next-library-module，同时消费上述标准入口。

这组入口明确选择 -fno-exceptions 的 native profile；源文件中启用 exceptions 时的条件案例保留，未宣称已经执行。本文仅记录实现接线和源码范围：本批没有编译、运行或进行任何校验。
