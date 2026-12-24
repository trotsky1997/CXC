// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "exception_type_match.hpp"

namespace cxc::interpret {
using namespace test;
namespace {
const char* hierarchy =
    "declare global @class_vtable : i8\n"
    "declare global @si_vtable : i8\n"
    "declare global @vmi_vtable : i8\n"
    "declare global @name : i8\n"
    "global @base_type = { ptr addr @class_vtable + 16 ptr addr @name }\n"
    "global @left_type = { ptr addr @class_vtable + 16 ptr addr @name }\n"
    "global @other_type = { ptr addr @class_vtable + 16 ptr addr @name }\n"
    "global @derived_type = { ptr addr @vmi_vtable + 16 ptr addr @name i32 0 i32 2 "
        "ptr addr @left_type i64 2 ptr addr @base_type i64 1026 }\n"
    "global @left_base_type = { ptr addr @si_vtable + 16 ptr addr @name ptr addr @base_type }\n"
    "global @right_base_type = { ptr addr @si_vtable + 16 ptr addr @name ptr addr @base_type }\n"
    "global @ambiguous_type = { ptr addr @vmi_vtable + 16 ptr addr @name i32 1 i32 2 "
        "ptr addr @left_base_type i64 2 ptr addr @right_base_type i64 1026 }\n"
    "global @private_type = { ptr addr @vmi_vtable + 16 ptr addr @name i32 0 i32 1 "
        "ptr addr @base_type i64 0 }\n"
    "global @mixed_type = { ptr addr @vmi_vtable + 16 ptr addr @name i32 1 i32 2 "
        "ptr addr @left_base_type i64 2 ptr addr @right_base_type i64 1024 }\n"
    "global @virtual_type = { ptr addr @vmi_vtable + 16 ptr addr @name i32 0 i32 1 "
        "ptr addr @base_type i64 -6141 }\n"
    "global @cycle_type = { ptr addr @si_vtable + 16 ptr addr @name ptr addr @cycle_type }\n"
    "global @broken_type = { ptr addr @vmi_vtable + 16 ptr addr @name i32 0 i32 2 "
        "ptr addr @base_type i64 2 }\n";
lowir::SymbolId id(const lowir::Program& program, std::string_view name) {
    for (lowir::SymbolId i = 0; i < program.symbols.size(); ++i)
        if (name == program.spelling(program.symbols[i].name)) return i;
    return lowir::kNoId;
}
void roles(lowir::Program& program) {
    for (auto& symbol : program.symbols) {
        const std::string_view name = program.spelling(symbol.name);
        if (name == "class_vtable") symbol.metadata.role = ir_model::SR_RTTI_CLASS;
        else if (name == "si_vtable") symbol.metadata.role = ir_model::SR_RTTI_SI;
        else if (name == "vmi_vtable") symbol.metadata.role = ir_model::SR_RTTI_VMI;
        else if (lowir::is_global_kind(symbol.kind)) symbol.metadata.role = ir_model::SR_RTTI_DATA;
    }
}
Result<ExceptionTypeMatch> match(const lowir::Program& program, std::string_view thrown, std::string_view caught) {
    return match_exception_type(program, id(program, thrown), id(program, caught));
}
const char* runtime =
    "declare function @__cxa_allocate_exception(%size : i64) -> ptr\n"
    "declare function @__cxa_throw(%object : ptr, %type : ptr, %destroy : ptr) -> void\n"
    "declare function @__cxa_begin_catch(%object : ptr) -> ptr\n"
    "declare function @__cxa_end_catch() -> void\n"
    "declare function @__cxa_rethrow() -> void\n"
    "global @destroyed_head : i32 = zero\n"
    "function @destroy(%object : ptr) -> void {\nblock ^entry:\n"
    "%head = load i32 %object\nstore i32 %head, @destroyed_head\nreturn void\n}\n"
    "function @raise() -> void {\nblock ^entry:\n"
    "%object = call ptr @__cxa_allocate_exception(8)\nstore i32 91, %object\n"
    "%base = index i8 %object, 4\nstore i32 42, %base\n"
    "%type = addr ptr @derived_type\n%destructor = addr ptr @destroy\n"
    "call void @__cxa_throw(%object, %type, %destructor)\nunreachable\n}\n";
}
TEST(InterpreterExceptionTypes, ExactSingleAndMultiplePublicBaseUseTypedOffsets) {
    Parsed input(hierarchy); ASSERT_TRUE(input.read) << input.error; roles(input.program);
    auto exact = match(input.program, "derived_type", "derived_type");
    ASSERT_TRUE(exact); EXPECT_TRUE(exact->matched); EXPECT_EQ(exact->adjustment, 0);
    auto single = match(input.program, "left_base_type", "base_type");
    ASSERT_TRUE(single); EXPECT_TRUE(single->matched); EXPECT_EQ(single->adjustment, 0);
    auto multiple = match(input.program, "derived_type", "base_type");
    ASSERT_TRUE(multiple); EXPECT_TRUE(multiple->matched); EXPECT_EQ(multiple->adjustment, 4);
    auto unrelated = match(input.program, "derived_type", "other_type");
    ASSERT_TRUE(unrelated); EXPECT_FALSE(unrelated->matched);
}
TEST(InterpreterExceptionTypes, PrivateAndAmbiguousBaseAreNonmatches) {
    Parsed input(hierarchy); ASSERT_TRUE(input.read) << input.error; roles(input.program);
    for (const auto name : {"private_type", "ambiguous_type", "mixed_type"}) {
        auto result = match(input.program, name, "base_type");
        ASSERT_TRUE(result) << result.error.message; EXPECT_FALSE(result->matched);
    }
}
TEST(InterpreterExceptionTypes, VirtualMatchesRemainExplicitAndMalformedHierarchiesHaveErrors) {
    Parsed input(hierarchy); ASSERT_TRUE(input.read) << input.error; roles(input.program);
    auto virtual_base = match(input.program, "virtual_type", "base_type");
    ASSERT_FALSE(virtual_base); EXPECT_EQ(virtual_base.error.code, ErrorCode::unsupported);
    EXPECT_NE(virtual_base.error.message.find("virtual-base"), std::string::npos);
    auto unrelated = match(input.program, "virtual_type", "other_type");
    ASSERT_TRUE(unrelated); EXPECT_FALSE(unrelated->matched);
    auto cycle = match(input.program, "cycle_type", "other_type");
    ASSERT_FALSE(cycle); EXPECT_EQ(cycle.error.code, ErrorCode::malformed);
    auto broken = match(input.program, "broken_type", "base_type");
    ASSERT_FALSE(broken); EXPECT_EQ(broken.error.code, ErrorCode::malformed);
}
TEST(InterpreterExceptionTypes, InternalIdentitiesDoNotCollapseByObjectSpelling) {
    Parsed input(hierarchy); ASSERT_TRUE(input.read) << input.error; roles(input.program);
    auto base = id(input.program, "base_type"), other = id(input.program, "other_type");
    input.program.symbols[other].metadata.object = input.program.symbols[base].name;
    input.program.symbols[base].metadata.binding = ir_model::SBM_INTERNAL;
    input.program.symbols[other].metadata.binding = ir_model::SBM_INTERNAL;
    auto internal = match_exception_type(input.program, base, other);
    ASSERT_TRUE(internal); EXPECT_FALSE(internal->matched);
    input.program.symbols[base].metadata.binding = ir_model::SBM_WEAK;
    input.program.symbols[other].metadata.binding = ir_model::SBM_WEAK;
    auto external = match_exception_type(input.program, base, other);
    ASSERT_TRUE(external); EXPECT_TRUE(external->matched);
}
TEST(InterpreterExceptionTypes, BaseCatchReadsAdjustedObjectButDestructorReceivesCompleteObject) {
    Parsed input(std::string(hierarchy) + runtime +
        "function @entry() -> i32 {\nblock ^entry:\neh_try ^handler\n"
        "call void @raise()\neh_end\nreturn i32 -1\n"
        "block ^handler:\neh_catch @other_type, 1\neh_catch @base_type, 2\neh_catch_all, 3\n"
        "%token = exception ptr\n%selector = exception_selector i32\n"
        "%selected = compare eq i32 %selector, 2\nbranch %selected, ^base, ^bad\n"
        "block ^base:\n%object = call ptr @__cxa_begin_catch(%token)\n%value = load i32 %object\n"
        "call void @__cxa_end_catch()\n%head = load i32 @destroyed_head\n"
        "%original = compare eq i32 %head, 91\nbranch %original, ^done, ^bad\n"
        "block ^done:\nreturn i32 %value\nblock ^bad:\nreturn i32 -2\n}\n");
    ASSERT_TRUE(input.read) << input.error; roles(input.program);
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result), nullptr); EXPECT_EQ(signed_value(*scalar(result)), 42);
}
TEST(InterpreterExceptionTypes, RethrowFromBaseCatchRestoresOriginalDerivedView) {
    Parsed input(std::string(hierarchy) + runtime +
        "function @inner() -> void {\nblock ^entry:\neh_try ^handler\n"
        "call void @raise()\neh_end\nreturn void\n"
        "block ^handler:\neh_catch @base_type, 1\n%token = exception ptr\n"
        "%base = call ptr @__cxa_begin_catch(%token)\neh_cleanup ^leave\n"
        "store i32 43, %base\ncall void @__cxa_rethrow()\nunreachable\n"
        "block ^leave:\n%again = exception ptr\ncall void @__cxa_end_catch()\neh_end\nresume\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\neh_try ^handler\n"
        "call void @inner()\neh_end\nreturn i32 -1\n"
        "block ^handler:\neh_catch @derived_type, 1\n%token = exception ptr\n"
        "%object = call ptr @__cxa_begin_catch(%token)\n%head = load i32 %object\n"
        "%base = index i8 %object, 4\n%value = load i32 %base\n"
        "call void @__cxa_end_catch()\n%original = compare eq i32 %head, 91\n"
        "branch %original, ^done, ^bad\nblock ^done:\nreturn i32 %value\n"
        "block ^bad:\nreturn i32 -2\n}\n");
    ASSERT_TRUE(input.read) << input.error; roles(input.program);
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result), nullptr); EXPECT_EQ(signed_value(*scalar(result)), 43);
}
}
