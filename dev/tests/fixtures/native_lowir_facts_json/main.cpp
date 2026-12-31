// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_facts.hpp"
#include <cx/native_output.hpp>
#include <cx/stdio.hpp>
using namespace cxc::gpu_compile;

static bool emit_and_check(const LowirFacts& facts,const std::string& name,bool nested_caps=false) {
    std::string material("prior");
    if(!write_lowir_facts_json(material,65536,facts,name) || material.empty()) return false;
    std::string exact("old");
    if(!write_lowir_facts_json(exact,material.size(),facts,name) || exact!=material) return false;
    std::string denied("preserve me");
    if(write_lowir_facts_json(denied,material.size()-1,facts,name) || denied!="preserve me") return false;
    if(write_lowir_facts_json(denied,0,facts,name) || denied!="preserve me") return false;
    if(nested_caps) {
        // Refuse inside each real nested counted helper, rather than only
        // at the last byte of the document. The prior owner stays unchanged.
        const char* markers[]={"\"unknownAtomicOrigins\":[","\"unknownPlainOrigins\":[",",\"lhs\":",",\"rhs\":"};
        for(const char* marker:markers) {
            const auto offset=material.find(marker);
            if(offset==std::string::npos)return false;
            const auto cap=offset+std::char_traits<char>::length(marker)+1;
            if(cap>=material.size()||write_lowir_facts_json(denied,cap,facts,name)||denied!="preserve me")return false;
        }
    }
    // One actual streamed serialization, then the identical independently
    // rendered counted string bytes, so the observer compares physical output.
    auto& output=cx::native::standard_output();
    return write_lowir_facts_json(output,facts,name) &&
           cx::native::output_write(output,material.data(),material.size());
}
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    LowirFacts empty;
    if(!emit_and_check(empty,"empty"))return 2;

    // Actual writer input records; no fabricated analyzer implementation.
    const char bytes[]={'A','"','\\','\n','\r','\t','\b','\f','\0',char(0xc3),char(0xa9)};
    const std::string name(bytes,sizeof bytes);
    LowirFacts rich;
    rich.complete=false;
    LowirDirectCallConstant constant;
    constant.caller=9;constant.callee=lowir::kNoId;constant.instruction=17;constant.ordinal=1;
    constant.temp=3;constant.fact.state=ConstState::known;constant.fact.value=~std::uint64_t{0};
    rich.direct_call_constants.arguments.push_back(constant);
    LowirFunctionFacts function;
    function.symbol=9;function.signature=2;function.name=name;function.object_name="object";
    function.source_file=name;function.location={1,12,4,0};
    function.live_borrow_stage.state=FactState::computed;
    function.live_borrow_stage.attempted=true;function.live_borrow_stage.completed=true;
    function.live_borrows.status=LiveBorrowStatus::complete;
    LowirLiveBorrowUse row;
    row.instruction=7;row.temporary=8;row.slot=2;row.reason=LiveAliasReason::unknown_call;
    row.location={1,42,5,0};row.source_file=name;function.live_borrows.rows.push_back(row);
    function.signed_ranges.temps.push_back({true,64,-9223372036854775807LL-1,9223372036854775807LL});
    function.value_intervals.temps.push_back({true,64,0,~std::uint64_t{0}});
    // Real copy-lifetime observations: missing, present partial, present
    // complete. Only the actual tag controls conditional JSON publication.
    LowirCopyLifetimeEffect absent;
    absent.instruction=31;absent.location={1,51,2,0};
    absent.source_range.slot=4;
    absent.destination_range.slot=6;
    function.copy_lifetime_effects.push_back(absent);
    LowirCopyLifetimeEffect partial;
    partial.instruction=32;partial.location={1,52,3,0};
    partial.source_range.slot=4;
    partial.source_range.offset=std::optional<std::uint64_t>{8};
    partial.source_range.bytes=std::optional<std::uint64_t>{4};
    partial.destination_range.slot=6;
    partial.destination_range.offset=std::optional<std::uint64_t>{2};
    partial.destination_range.bytes=std::optional<std::uint64_t>{4};
    partial.origin_match.same_slot=std::optional<bool>{false};
    partial.origin_match.same_range=std::optional<bool>{false};
    LowirMemoryInitializationCopy init;
    init.instruction=32;init.slot=6;init.byte_offset=2;init.bytes=4;
    init.source_known=true;init.partial_write=true;init.source_file=name;
    partial.publish_initialization(init);
    function.copy_lifetime_effects.push_back(partial);
    LowirCopyLifetimeEffect complete;
    complete.instruction=33;complete.location={1,53,4,0};complete.zero_init=true;
    complete.destination_range.slot=7;
    complete.destination_range.offset=std::optional<std::uint64_t>{0};
    complete.destination_range.bytes=std::optional<std::uint64_t>{16};
    init.instruction=33;init.slot=7;init.byte_offset=0;init.bytes=16;
    init.zero_init=true;init.source_known=false;init.partial_write=false;init.complete_slot=true;
    complete.publish_initialization(init);
    function.copy_lifetime_effects.push_back(complete);
    // Actual use-def serialization roles: defined instruction wins even
    // for a matching parameter ID; unresolved rows search the bounded list.
    function.use_def_input.instruction_ids.push_back(17);
    function.use_def_input.instruction_ids.push_back(23);
    function.use_def_input.parameter_ids.push_back(2);
    function.use_def_input.parameter_ids.push_back(7);
    function.use_def.uses.push_back(UseRecord{2,1,0});
    function.use_def.uses.push_back(UseRecord{7,0,use_def_unresolved});
    function.use_def.uses.push_back(UseRecord{9,use_def_unresolved,use_def_unresolved});
    function.use_def.use_offsets.push_back(0);
    function.use_def.use_offsets.push_back(1);
    function.use_def.use_offsets.push_back(1);
    function.use_def.use_indices.push_back(0);
    // Real precomputed policy inputs, not detector execution: one exact
    // direct stack-epoch record and two independently completed stages.
    function.stack_lifetime_stage.state=FactState::computed;
    function.stack_lifetime_stage.attempted=true;
    function.stack_lifetime_stage.completed=true;
    function.pointer_origin_stage.state=FactState::computed;
    function.pointer_origin_stage.attempted=true;
    function.pointer_origin_stage.completed=true;
    function.stack_epochs.push_back(LowirStackEpochAccess{
        42,7,11,30,2,{1,61,5,0},StackAccessKind::store});
    function.mixed_atomic.unknown_atomic_origins.push_back(LowirUnknownAtomicOrigin{71,5});
    function.mixed_atomic.unknown_atomic_origins.push_back(LowirUnknownAtomicOrigin{72,lowir::kNoId});
    function.mixed_atomic.unknown_plain_origins.push_back(LowirUnknownPlainOrigin{73,6});
    function.integer_faults_computed=true;
    LowirIntegerFault division;
    division.kind=IntegerFaultKind::divide_by_zero;division.instruction=74;division.block=3;division.width=32;
    division.rhs={IntegerEvidenceKind::literal,0};division.location={1,71,2,0};division.source_file=name;
    function.integer_faults.push_back(division);
    LowirIntegerFault shift;
    shift.kind=IntegerFaultKind::shift_count_outside_width;shift.instruction=75;shift.block=3;shift.width=64;
    shift.lhs={IntegerEvidenceKind::constant_fact,7};shift.rhs={IntegerEvidenceKind::literal,64};
    shift.location={1,72,3,0};shift.source_file=name;
    function.integer_faults.push_back(shift);
    rich.functions.push_back(static_cast<LowirFunctionFacts&&>(function));
    // Exercise both actual template instantiations with empty ranges too.
    LowirFunctionFacts empty_observations;
    empty_observations.symbol=10;empty_observations.signature=2;empty_observations.name="empty-observations";
    rich.functions.push_back(static_cast<LowirFunctionFacts&&>(empty_observations));
    if(!emit_and_check(rich,name,true))return 3;

    // Old lowir quote policy preserves raw high bytes. Never misrepresent
    // an arbitrary invalid high byte as well-formed UTF-8 JSON.
    const char invalid[]={char(0xff)};
    if(!emit_and_check(empty,std::string(invalid,1)))return 4;

    // Real task-owned read-only file. Borrowed output must fail sticky and
    // leave ownership/close with the caller, not alter its bytes.
    FILE* file=fopen(argv[1],"r");
    if(!file)return 5;
    bool refused=false;
    {
        cx::native::OutputStream output(file);
        const bool accepted=write_lowir_facts_json(output,empty,"denied");
        refused=!accepted && !cx::native::output_good(output) &&
                 !cx::native::output_write(output,"x",1);
    }
    const int closed=fclose(file);
    if(!refused||closed!=0)return 6;
    if(!cx::native::flush_standard_output())return 7;
    return 42;
}
