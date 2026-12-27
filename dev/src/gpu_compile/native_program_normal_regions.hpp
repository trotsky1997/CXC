#pragma once
#include "gpu_compile/native_program_provider_writes.hpp"
#include "gpu_compile/native_program_tag_read.hpp"
#include "gpu_compile/native_program_guard_edge.hpp"
#include "gpu_compile/native_program_caller_memory.hpp"

namespace cxc { namespace gpu_compile {
// Owning numeric results of actual Program kernels, never JSON or sema
// pointers. Normal paths only: not general initialization or lifetime.
struct NativeProgramNormalRegionContext {
    NativeProgramProviderWrites provider;
    NativeProgramTagRead tag;
    NativeProgramGuardEdge guard;
};
struct NativeProgramNormalOwner {
    lowir::SlotId slot=lowir::kNoId;
    lowir::SymbolId provider=lowir::kNoId,tag_accessor=lowir::kNoId;
    lowir::InstId provider_call=lowir::kNoId,tag_call=lowir::kNoId,provider_return=lowir::kNoId,
        tag_load=lowir::kNoId,guard_branch=lowir::kNoId;
    lowir::BlockId continuation=lowir::kNoId;
    unsigned tag_bit=2,write_count=0;
    std::array<NativeProgramFieldSite,3> writes{};
};
struct NativeProgramNormalReadCoverage {
    lowir::SlotId slot=lowir::kNoId;
    lowir::SymbolId provider=lowir::kNoId;
    lowir::InstId provider_store=lowir::kNoId,caller_read=lowir::kNoId,
        provider_call=lowir::kNoId,tag_call=lowir::kNoId,branch=lowir::kNoId;
    lowir::BlockId read_block=lowir::kNoId;
    uint64_t offset=0;
    unsigned width=0;
};
struct NativeProgramNormalRegions {
    const char* error="memory";
    lowir::SymbolId caller=lowir::kNoId;
    unsigned owner_count=0,region_count=0,read_count=0,tag_count=0;
    std::array<NativeProgramNormalOwner,4> owners{};
    std::array<NativeProgramNormalReadCoverage,6> reads{};
    bool observed()const{return error==nullptr;}
};
inline NativeProgramNormalRegions observe_native_program_normal_regions(
        const NativeProgramCallerMemory& memory,const std::array<NativeProgramNormalRegionContext,6>& context) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramNormalRegions r;r.error=why;return r;};
    if(!memory.observed()||memory.caller==kNoId||memory.owners!=4||memory.calls!=8||memory.reads!=6||
        memory.pointer_temps!=30||memory.address_roots!=14||memory.indices!=16)return fail("memory");
    NativeProgramNormalRegions out;out.caller=memory.caller;
    std::array<unsigned,4> consumed{};
    const auto same_field=[](const NativeProgramFieldSite& a,const NativeProgramFieldSite& b){
        return a.instruction==b.instruction&&a.offset==b.offset&&a.width==b.width&&a.depth==b.depth;
    };
    for(unsigned i=0;i<memory.bindings.size();++i) {
        const auto& binding=memory.bindings[i];const auto& row=binding.site;const auto& cx=context[i];
        const auto& p=cx.provider;const auto& tag=cx.tag;const auto& g=cx.guard;
        if(!p.observed()||!tag.observed()||!g.observed())return fail("prerequisite");
        if(row.caller!=memory.caller||row.destination>=4||row.callee!=p.symbol||
            row.boolean_getter!=tag.symbol||p.symbol==kNoId||tag.symbol==kNoId||
            binding.provider==kNoId||binding.tag==kNoId||binding.provider==binding.tag||
            row.guard_bit!=(p.error_alternative?0u:1u)||tag.offset!=16||tag.width!=1||
            tag.load==kNoId||tag.returned==kNoId||tag.covered_instructions!=5||tag.covered_uses!=4)
            return fail("identity");
        if(g.caller!=row.caller||g.provider_call!=binding.provider||g.tag_call!=binding.tag||
            g.owner!=row.destination||g.read!=row.field.instruction||g.guard_bit!=row.guard_bit||
            g.branch==kNoId||g.from==kNoId||g.continuation==kNoId||g.read_block==kNoId||
            g.from==g.continuation||(row.guard_bit?(g.compare==kNoId):(g.compare!=kNoId)))
            return fail("guard");
        const bool error=p.error_alternative;const unsigned count=error?3:2;
        if(p.regions!=count||p.returned==kNoId||p.covered_instructions!=(error?11u:8u)||
            p.covered_uses!=(error?10u:7u))return fail("write-set");
        constexpr uint64_t offsets[2][3]={{0,16,0},{0,8,16}};
        constexpr unsigned widths[2][3]={{8,1,0},{1,8,1}},depths[2][3]={{2,1,0},{3,3,1}};
        unsigned match=count;
        for(unsigned j=0;j<count;++j) {
            const auto& w=p.stores[j];
            if(w.instruction==kNoId||w.instruction==p.returned||w.offset!=offsets[error][j]||
                w.width!=widths[error][j]||w.depth!=depths[error][j])return fail("write-set");
            for(unsigned k=0;k<j;++k)if(p.stores[k].instruction==w.instruction)return fail("store-identity");
            if(j+1<count&&w.offset==row.field.offset&&w.width==row.field.width&&w.depth==row.field.depth)match=j;
        }
        if(match==count||row.field.instruction==kNoId)return fail("read-region");
        auto& owner=out.owners[row.destination];
        if(!owner.write_count) {
            for(const auto& other:out.owners)if(other.write_count&&
                (other.provider_call==binding.provider||other.tag_call==binding.tag||
                 other.provider_call==binding.tag||other.tag_call==binding.provider))return fail("call-identity");
            owner.slot=row.destination;owner.provider=p.symbol;owner.tag_accessor=tag.symbol;
            owner.provider_call=binding.provider;owner.tag_call=binding.tag;
            owner.provider_return=p.returned;owner.tag_load=tag.load;owner.guard_branch=g.branch;
            owner.continuation=g.continuation;owner.tag_bit=row.guard_bit;owner.write_count=count;
            owner.writes=p.stores;++out.owner_count;++out.tag_count;out.region_count+=count;
        }else {
            if(owner.provider!=p.symbol||owner.tag_accessor!=tag.symbol||owner.provider_call!=binding.provider||
                owner.tag_call!=binding.tag||owner.provider_return!=p.returned||owner.tag_load!=tag.load||
                owner.guard_branch!=g.branch||owner.continuation!=g.continuation||owner.tag_bit!=row.guard_bit||
                owner.write_count!=count)return fail("owner-identity");
            for(unsigned j=0;j<count;++j)if(!same_field(owner.writes[j],p.stores[j]))return fail("store-identity");
        }
        if(consumed[row.destination]&(1u<<match))return fail("duplicate-region");
        for(unsigned j=0;j<i;++j)if(out.reads[j].caller_read==row.field.instruction)return fail("duplicate-read");
        consumed[row.destination]|=1u<<match;
        out.reads[i]={row.destination,p.symbol,p.stores[match].instruction,row.field.instruction,
            binding.provider,binding.tag,g.branch,g.read_block,row.field.offset,row.field.width};
        ++out.read_count;
    }
    if(out.owner_count!=4||out.region_count!=10||out.tag_count!=4||out.read_count!=6)return fail("counts");
    for(unsigned i=0;i<4;++i)
        if(consumed[i]!=(out.owners[i].tag_bit?1u:3u))return fail("uncovered-region");
    out.error=nullptr;return out;
}

} }
