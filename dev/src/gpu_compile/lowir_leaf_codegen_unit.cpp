// Source-only fixtures: construct typed LowIR records directly for callers
// that exercise describe_leaf; no native object or executable memory involved.
#include "lowir_leaf_codegen.hpp"

namespace gpu_compile::fixtures {

struct FixtureShape {
  lowir::Type result = lowir::Type::scalar(lowir::TypeKind::I32);
  lowir::Opcode return_opcode = lowir::Opcode::Return;
  lowir::Value returned = lowir::Value::none();
  BinaryOp operation = BinaryOp::Add;
};

// The binary fixture records the intended typed shape. A producer uses
// lowir::FunctionBuilder to materialize its parameter temps and instruction
// operands before passing the resulting Program to describe_leaf.
constexpr FixtureShape constant_i32{lowir::Type::scalar(lowir::TypeKind::I32),
                                    lowir::Opcode::Return, lowir::Value::none(), BinaryOp::Add};
constexpr FixtureShape binary_i32_add{lowir::Type::scalar(lowir::TypeKind::I32),
                                      lowir::Opcode::Return, lowir::Value::none(), BinaryOp::Add};
constexpr FixtureShape binary_i32_sub{lowir::Type::scalar(lowir::TypeKind::I32),
                                      lowir::Opcode::Return, lowir::Value::none(), BinaryOp::Sub};
constexpr FixtureShape binary_i32_and{lowir::Type::scalar(lowir::TypeKind::I32),
                                      lowir::Opcode::Return, lowir::Value::none(), BinaryOp::And};
constexpr FixtureShape binary_i32_or{lowir::Type::scalar(lowir::TypeKind::I32),
                                     lowir::Opcode::Return, lowir::Value::none(), BinaryOp::Or};
constexpr FixtureShape binary_i32_xor{lowir::Type::scalar(lowir::TypeKind::I32),
                                      lowir::Opcode::Return, lowir::Value::none(), BinaryOp::Xor};

} // namespace gpu_compile::fixtures
