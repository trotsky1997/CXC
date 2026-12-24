// SPDX-License-Identifier: Apache-2.0
#include "interpreter/engine.hpp"
#include "interpreter/integer_sort_calls.hpp"
#include "interpreter/math_classification_calls.hpp"
#include "interpreter/repl.hpp"
#include "interpreter/repl_history_range.hpp"
#include "interpreter/repl_type_display.hpp"
#include "interpreter/string_view_slice_calls.hpp"
#include "lowir/text_reader.h"

#include <array>
#include <cassert>
#include <cmath>
#include <string>
#include <variant>
#include <vector>

using namespace cxc::interpret;

int main() {
    lowir::Program program;
    std::string error;
    const std::string lowir_source =
        "function @inc(%a : i64) -> i64 {\nblock ^entry:\n"
        "%v = binary add i64 %a, 1\nreturn i64 %v\n}\n"
        "function @main() -> i64 {\nblock ^entry:\n"
        "%v = call i64 @inc(41)\nreturn i64 %v\n}\n";
    assert(lowir::read_program_text(program,lowir_source,"interpreter_native_features.lowir",error));
    auto execution=Engine(program).run("main");
    assert(execution);
    const auto* value=std::get_if<Scalar>(&execution->returned);
    assert(value&&signed_value(*value)==42);

    auto positive=make_float(lowir::TypeKind::F64,0.0);
    auto negative=make_float(lowir::TypeKind::F64,-0.0);
    assert(positive&&negative);
    auto min_value=math_classification_scalar("fmin",*positive,*negative,lowir::TypeKind::F64);
    auto max_value=math_classification_scalar("fmax",*positive,*negative,lowir::TypeKind::F64);
    assert(min_value&&std::signbit(float_value(*min_value)));
    assert(max_value&&!std::signbit(float_value(*max_value)));

    Memory memory;
    const std::array<std::uint8_t,4> bytes{'a',0,'b','c'};
    auto object=memory.allocate(bytes.size());
    assert(object&&memory.write_bytes(*object,bytes));
    const StringViewSlice whole{*object,bytes.size()};
    auto needle=string_view_slice(memory,whole,1,2);
    assert(needle);
    auto offset=string_view_find(memory,whole,*needle);
    assert(offset&&offset->has_value()&&**offset==1);

    auto numbers=memory.allocate(3*8);
    assert(numbers);
    const auto kind=lowir::TypeKind::I64;
    const std::array<std::uint64_t,3> unsorted{UINT64_MAX,1,UINT64_C(0x8000000000000000)};
    for(std::size_t i=0;i<unsorted.size();++i) {
        auto at=memory.advance(*numbers,static_cast<std::int64_t>(i*8));
        assert(at&&memory.store(*at,Scalar{kind,unsorted[i]}));
    }
    assert(cx_sort_u64(memory,*numbers,unsorted.size()));
    auto index=cx_bsearch_u64(memory,*numbers,unsorted.size(),Scalar{kind,UINT64_MAX});
    assert(index&&*index==2);

    Session session;
    auto declared=session.submit("int answer = 40;");
    assert(declared);
    auto response=session.submit("answer + 2");
    assert(response&&response->has_value&&signed_value(response->value)==42);
    const auto& variables=session.variables();
    assert(variables.contains("answer"));
    assert(!format_repl_binding_type(variables.at("answer")).empty());
    return 0;
}
