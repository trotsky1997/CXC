// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include "native/object/native_strict_machine.h"
#include "native/object/object_file.h"
#include "native/object/native_program_provider_machine.hpp"
#include <array>
#include <initializer_list>
namespace native {
// Actual placed caller frame, outgoing ABI and read footprint only. The
// unchanged generic machine validator separately validates instruction/
// branch boundaries. An optional independent scalar-control observation
// consumes the actual preopt numeric seal; no source/ABI/exception claim.
inline cxc::gpu_compile::NativeProgramPhysicalAbiObservation observe_native_program_caller_machine(
        const object::ObjectFile& o,const std::vector<MachineFunctionRange>& ranges,
        const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,
        const cxc::gpu_compile::NativeProgramSelectedAbiObservation& selected) {
    using namespace cxc::gpu_compile;using namespace object;
    const auto fail=[](const char* why){NativeProgramPhysicalAbiObservation r;r.error=why;return r;};
    if(o.architecture!=target_model::Architecture::X86_64||!seal.observed()||!selected.observed()||
       seal.caller!=selected.caller||seal.count!=8||selected.calls!=8||selected.provider_calls!=4||
       selected.tag_calls!=4||selected.register_arguments!=12||selected.stack_bytes||ranges.size()!=5)
        return fail("selected caller physical prerequisite");
    const auto find=[&](uint32_t id)->const MachineFunctionRange* {
        const MachineFunctionRange* found=nullptr;
        for(const auto& r:ranges)if(r.lowir_symbol==id){if(found)return nullptr;found=&r;}
        return found;
    };
    for(unsigned i=0;i<ranges.size();++i) {
        const auto& r=ranges[i];
        if(r.lowir_symbol==UINT32_MAX||!r.object_symbol||r.object_symbol>=o.symbols.size()||
           !r.section||r.section>=o.sections.size()||!r.size||r.size>512)return fail("physical range");
        const auto& sym=o.symbols[r.object_symbol];const auto& sec=o.sections[r.section];
        if(sym.type!=SymbolType::Function||sym.alternate_entry||sym.section!=r.section||
           sym.value!=r.offset||sym.size!=r.size||sec.kind!=SectionKind::Text||
           sec.size!=sec.bytes.size()||r.offset>sec.size||r.size>sec.size-r.offset)return fail("physical range");
        for(unsigned j=0;j<i;++j) {
            const auto& prior=ranges[j];
            if(prior.lowir_symbol==r.lowir_symbol||prior.object_symbol==r.object_symbol||
               (prior.section==r.section&&r.offset<prior.offset+prior.size&&prior.offset<r.offset+r.size))
                return fail("physical range overlap");
        }
    }
    const auto* caller=find(seal.caller);if(!caller)return fail("physical caller range");
    const auto& sec=o.sections[caller->section];const auto& b=sec.bytes;
    uint64_t at=caller->offset,end=at+caller->size;
    NativeProgramPhysicalAbiObservation out;
    const bool wants_control=seal.control.observed();
    CallerControlGraph control;bool control_ok=wants_control;
    unsigned branch_start=0,branch_target=0,branch_fallthrough=0;
    bool branch_eq=false;uint64_t compare_literal=0;uint32_t return_bits=0;
    std::array<unsigned,4> return_jumps{};
    const auto offset=[&]{return unsigned(at-caller->offset);};
    const auto node=[&](unsigned start,CallerControlNode value) {
        if(wants_control&&!control.add(start,value))control_ok=false;
    };
    const auto conditional=[&](unsigned bit) {
        node(branch_start,{CallerControlKind::branch,
             branch_eq?branch_target:branch_fallthrough,
             branch_eq?branch_fallthrough:branch_target,kControlAbsent,bit});
    };
    const auto take=[&](uint8_t& x){if(at==end)return false;x=b[at++];return true;};
    const auto exact=[&](std::initializer_list<uint8_t> bytes) {
        for(auto expected:bytes){uint8_t x=0;if(!take(x)||x!=expected)return false;}return true;
    };
    const auto u=[&](unsigned width,uint64_t& value) {
        value=0;for(unsigned i=0;i<width;++i){uint8_t x=0;if(!take(x))return false;value|=uint64_t(x)<<(i*8);}return true;
    };
    const auto disp=[&](int& value){uint8_t x=0;if(!take(x))return false;value=x<128?int(x):int(x)-256;return true;};
    const auto lea=[&](int& off){if(!exact({0x48,0x8d,0x7d})||!disp(off))return false;++out.caller_instructions;return true;};
    const auto scalar_argument=[&](uint64_t expected) {
        uint64_t actual=0;
        if(at<end&&b[at]==0x33) {if(!exact({0x33,0xf6}))return false;}
        else if(at+1<end&&b[at]==0x48&&b[at+1]==0xbe) {
            if(!exact({0x48,0xbe})||!u(8,actual))return false;
        }else {
            if(!exact({0x48,0xc7,0xc6})||!u(4,actual))return false;
            if(actual&UINT64_C(0x80000000))actual|=UINT64_C(0xffffffff00000000);
        }
        ++out.caller_instructions;return actual==expected;
    };
    const auto branch=[&](bool conditional) {
        branch_start=offset();uint8_t op=0;if(!take(op))return false;
        unsigned width=0;
        if(conditional&&(op==0x74||op==0x75))width=1;
        if(!conditional&&(op==0xe9||op==0xeb))width=op==0xe9?4:1;
        uint64_t relative=0;if(!width||!u(width,relative))return false;
        const auto sign=uint64_t(1)<<(8*width-1);
        const auto delta=(relative&sign)?int64_t(relative)-int64_t(sign*2):int64_t(relative);
        const auto target=int64_t(at)+delta;
        if(target<int64_t(caller->offset)||target>=int64_t(end))return false;
        branch_target=unsigned(target-int64_t(caller->offset));
        branch_fallthrough=offset();branch_eq=op==0x74;
        ++out.caller_instructions;return true;
    };
    const auto compare_read=[&](const NativeProgramCallerAbiSite::ReadFootprint& f,int base) {
        int off=0;uint64_t literal=0;
        if(f.width==1) {
            if(!exact({0x80,0x7d})||!disp(off)||!u(1,literal))return false;
        }else if(f.width==8) {
            if(at+1<end&&b[at]==0x49&&b[at+1]==0xbb) {
                if(!exact({0x49,0xbb})||!u(8,literal)||!exact({0x4c,0x39,0x5d})||!disp(off))return false;
                ++out.caller_instructions;
            }else {
                if(!exact({0x48,0x83,0x7d})||!disp(off)||!u(1,literal))return false;
                if(literal&128)literal|=UINT64_MAX-255;
            }
        }else return false;
        if(f.offset>24||f.width>24-f.offset||off!=base+int(f.offset))return false;
        compare_literal=literal;++out.caller_instructions;++out.reads;return true;
    };
    const auto eax=[&]{uint64_t bits=0;if(!exact({0xb8})||!u(4,bits))return false;return_bits=uint32_t(bits);++out.caller_instructions;return true;};
    const auto call=[&](const NativeProgramCallerAbiSite& site,uint64_t& offset) {
        const auto* target=find(site.callee);if(!target||target==caller)return false;
        offset=at-caller->offset;
        if(!exact({0xe8}))return false;
        const auto field=at;uint64_t bits=0;if(!u(4,bits)||bits)return false;
        unsigned matches=0;
        for(const auto& r:sec.relocations)if(r.offset==field) {
            if((r.type!=R_X86_64_PLT32&&r.type!=R_X86_64_PC32)||r.symbol!=target->object_symbol||r.addend!=-4)return false;
            ++matches;
        }
        if(matches!=1)return false;
        ++out.call_relocations;++out.calls;++out.caller_instructions;
        out.register_arguments+=site.provider?2:1;return true;
    };
    if(!exact({0x55})||!exact({0x48,0x89,0xe5})||!exact({0x48,0x83,0xec}))
        return fail("caller physical frame prologue");
    uint8_t frame=0;if(!take(frame)||frame!=4*24)return fail("caller actual frame extent");
    out.frame_bytes=frame;out.caller_instructions=3;control.entry=offset();
    unsigned slots=0,used=0;
    uint32_t tag_symbol=UINT32_MAX;
    for(unsigned i=0;i<4;++i) {
        const auto& a=selected.rows[2*i].site;const auto& tag=selected.rows[2*i+1].site;
        if(!a.provider||tag.provider||a.slot>=4||tag.slot!=a.slot||(slots&(1u<<a.slot))||
           a.read_count!=tag.read_count||!a.read_count||a.read_count>2)return fail("physical selected owner order");
        slots|=1u<<a.slot;
        if(tag_symbol==UINT32_MAX)tag_symbol=tag.callee;
        if(tag_symbol!=tag.callee||a.callee==tag.callee)return fail("physical tag identity");
        for(const auto* site:{&a,&tag}) {
            unsigned match=seal.sites.size();
            for(unsigned j=0;j<seal.sites.size();++j)if(seal.sites[j].call==site->call) {
                if(match!=seal.sites.size())return fail("duplicate sealed physical call");match=j;
            }
            if(match==seal.sites.size()||(used&(1u<<match)))return fail("physical call identity");
            const auto& expected=seal.sites[match];
            if(expected.callee!=site->callee||expected.slot!=site->slot||expected.provider!=site->provider||
               expected.value!=site->value||expected.read_count!=site->read_count)return fail("physical seal identity");
            for(unsigned j=0;j<site->read_count;++j)
                if(expected.reads[j].offset!=site->reads[j].offset||expected.reads[j].width!=site->reads[j].width)
                    return fail("physical seal footprint");
            used|=1u<<match;
        }
        const auto provider_start=offset();int first=0,second=0;
        if(!lea(first)||first< -int(frame)||first> -24||first%8)return fail("physical destination frame slot");
        for(unsigned j=0;j<out.owners;++j) {
            const auto prior=out.slots[j].frame_offset;
            if(first<prior+24&&prior<first+24)return fail("physical owner overlap");
        }
        auto& owner=out.slots[out.owners];owner.slot=a.slot;owner.frame_offset=first;
        if(!scalar_argument(a.value)||!call(a,owner.provider_call_offset))
            return fail("physical call argument or relocation");
        const auto tag_start=offset();
        node(provider_start,{CallerControlKind::event,tag_start,kControlAbsent,a.call});
        if(!lea(second)||second!=first||!call(tag,owner.tag_call_offset))
            return fail("physical call argument or relocation");
        const auto tag_test=offset();
        if(!exact({0x84,0xc0}))return fail("physical tag payload test");
        node(tag_start,{CallerControlKind::event,tag_test,kControlAbsent,tag.call});
        node(tag_test,{CallerControlKind::next,offset()});
        ++out.caller_instructions;++out.tag_tests;
        if(!branch(true))return fail("physical tag branch encoding");
        conditional(a.slot);
        for(unsigned j=0;j<a.read_count;++j) {
            const auto start=offset();
            if(!compare_read(a.reads[j],first)||!branch(true))return fail("physical read footprint or branch encoding");
            if(wants_control) {
                unsigned match=6;
                for(unsigned k=0;k<6;++k) {
                    const auto& read=seal.control.reads[k];
                    if(read.slot==a.slot&&read.offset==a.reads[j].offset&&read.width==a.reads[j].width) {
                        if(match!=6)control_ok=false;match=k;
                    }
                }
                if(match==6||seal.control.reads[match].literal!=compare_literal)control_ok=false;
                else {
                    node(start,{CallerControlKind::event,branch_start,kControlAbsent,seal.control.reads[match].inst});
                    conditional(4+match);
                }
            }
            ++owner.reads;
        }
        const auto failed_return=offset();
        if(!eax()||!branch(false))return fail("physical return branch encoding");
        CallerControlNode ret;ret.kind=CallerControlKind::returned;ret.returned=return_bits;
        node(failed_return,ret);return_jumps[i]=branch_target;
        ++out.owners;
    }
    const auto success_return=offset();
    if(!eax())return fail("caller physical epilogue/trailing bytes");
    CallerControlNode ret;ret.kind=CallerControlKind::returned;ret.returned=return_bits;
    node(success_return,ret);
    for(auto jump:return_jumps)if(jump!=offset())control_ok=false;
    if(!exact({0xc9})||!exact({0xc3})||at!=end)return fail("caller physical epilogue/trailing bytes");
    out.caller_instructions+=2;out.caller_bytes=at-caller->offset;
    // Eight text relocations in the caller's range, no extra executable
    // relocation. Other section (debug) relocations are generic evidence.
    if(sec.relocations.size()!=8)return fail("additional caller text relocation");
    const auto* tag=find(tag_symbol);
    if(!tag||tag==caller||tag->size!=10)return fail("physical tag range");
    const auto& ts=o.sections[tag->section];
    if(!ts.relocations.empty())return fail("physical tag relocation");
    const std::array<uint8_t,10> encoding{0x55,0x48,0x89,0xe5,0x0f,0xb6,0x47,0x10,0x5d,0xc3};
    for(unsigned i=0;i<encoding.size();++i)
        if(ts.bytes[tag->offset+i]!=encoding[i])return fail("physical tag byte return payload");
    out.tag_bytes=tag->size;out.tag_instructions=5;
    if(slots!=15||used!=255||out.owners!=4||out.calls!=8||out.call_relocations!=8||
       out.register_arguments!=12||out.reads!=6||out.tag_tests!=4)return fail("physical ABI coverage");
    out.error.clear();
    if(!wants_control)out.control.error=seal.control.error;
    else if(!control_ok)out.control.error="physical scalar literal/return target";
    else out.control=reconcile_native_program_caller_control(seal.control,control);
    out.provider_machine=observe_native_program_provider_machine(o,ranges,seal,out);
    return out;
}
}
