// SPDX-License-Identifier: Apache-2.0
#include "native/object/native_strict_abi.h"
#include "native/object/native_strict_parser_forward.h"
#include "gpu_compile/native_strict_parser_forward_lowir.hpp"
#include "native/object/object_file.h"
#include "gpu_compile/native_strict_parser_lowir.hpp"
#include "native/object/native_strict_arithmetic.hpp"
#include "native/object/native_program_candidate_machine.hpp"
#include "native/object/native_source_result_echo_mir.hpp"
#include "lowir/program.h"
#include "native/mir/mir.h"

#include <bit>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace native {
namespace {
using lowir::Type;
using lowir::TypeKind;
constexpr uint32_t kMaxParameters=1024;
constexpr std::size_t kWorkLimit=1u<<20;
constexpr uint32_t kNoInstruction=UINT32_MAX;

unsigned scalar_payload(TypeKind kind) {
    switch(kind) {
    case TypeKind::U8:return 1; // actual C++ bool ABI payload, not SSA-only i1
    case TypeKind::I32: case TypeKind::U32:return 4;
    case TypeKind::I64: case TypeKind::Ptr:return 8;
    default:return 0;
    }
}
unsigned store_width(TypeKind kind) {
    return kind==TypeKind::I8||kind==TypeKind::I1 ? 1 :
        kind==TypeKind::I64 ? 8 : scalar_payload(kind);
}
bool closed_scalar(Type type,bool result=false) {
    const auto kind=type.kind();
    return ((scalar_payload(kind)&&kind!=TypeKind::Ptr) || (result && kind==TypeKind::Void)) &&
        type==Type::scalar(kind);
}
// psABI 3.2.3. The class must have been recorded by typed lowering.
// Neither a 16-byte extent nor an i128 is itself a pair of object halves.
bool integer_pair(Type type,uint8_t classes) {
    const unsigned pair=unsigned(ir_model::OC_STATED)|ir_model::EB_INTEGER|(ir_model::EB_INTEGER<<2);
    return type==Type::object(16,3)&&classes==pair;
}
using PairKind=NativeStrictPairKind;
using Role=NativeStrictArithmeticRole;
struct Boundary {
    const lowir::Signature* signature;
    uint32_t mask,reg_count,stack_count,stack_bytes;
    uint32_t pair_count,pair_mask;
    bool pair_return;
    bool has_pairs() const {return pair_count||pair_return;}
};

#include "native/object/native_strict_parser_mir.inc"
#include "native/object/native_strict_parser_forward_mir.inc"

class Check {
    const lowir::Program& program_;
    const Function& machine_;
    const uint32_t symbol_;
    NativeStrictAbiResult out_;
    const NativeStrictAllocationAbiIdentity* allocation_;
    const NativeStrictExpectedProviderAbiIdentity* provider_;
    const NativeProgramCandidateAbiBoundary* candidate_;
    const NativeStrictArithmeticAbi* arithmetic_;
    const ParserContracts* parser_=nullptr;
    const NativeStrictParserForward* forward_=nullptr;
    std::unordered_map<uint32_t,NativeStrictArithmeticFunction> arithmetic_owners_;
    std::size_t allocation_calls_=0,release_calls_=0;
    bool allocation_boundary(uint32_t symbol) const {
        return allocation_&&symbol_==allocation_->function&&
            (symbol==allocation_->allocate||symbol==allocation_->release);
    }
    std::unordered_map<uint32_t,Boundary> boundaries_;
    // Selected plans precede block layout, so match per-target multiplicity
    // here. Only the final MIR supplies the physical transfer order.
    std::unordered_map<uint32_t,std::size_t> planned_;
    std::size_t work_remaining_=kWorkLimit;
    uint32_t instruction_=kNoInstruction,block_first_=0,block_end_=0;
    bool pair_frame_=false;
    std::unordered_map<int32_t,uint32_t> pair_inputs_;
    std::unordered_set<int32_t> pair_homes_;
#include "native/object/native_strict_arithmetic_mir.inc"
#include "native/object/native_strict_byte_mir.inc"
    bool reject(const char* message) {
        if(out_.unsupported.empty()) {
            out_.unsupported=message;out_.instruction=instruction_;
        }
        return false;
    }
    bool work(std::size_t n=1) {
        if(n>work_remaining_)return reject("native Strict ABI work limit exceeded");
        work_remaining_-=n;return true;
    }
    const Boundary* boundary(uint32_t symbol) {
        const auto seen=boundaries_.find(symbol);
        if(seen!=boundaries_.end())return &seen->second;
        if(symbol>=program_.symbols.size()) {
            reject("ABI call symbol outside actual unit");return nullptr;
        }
        const auto& s=program_.symbols[symbol];
        const bool imported=forward_&&symbol==forward_->lowir->target;
        if(forward_&&!imported&&symbol!=symbol_) {
            reject("parser forwarder has an unrelated ABI boundary");return nullptr;
        }
        const bool external=allocation_boundary(symbol);
        const bool alloc=external&&symbol==allocation_->allocate;
        if(s.kind!=((external||imported)?lowir::SymbolKind::FunctionDeclaration:lowir::SymbolKind::FunctionDefinition)||
           s.detail>=program_.functions.size()||!s.name||s.name>=program_.names.size()||
           (s.metadata.object&&s.metadata.object>=program_.names.size())||
           (s.metadata.linkage!=ir_model::LLM_DEFAULT&&s.metadata.linkage!=ir_model::LLM_C)) {
            reject("ABI call has no concrete owned function symbol");return nullptr;
        }
        const auto id=program_.functions[s.detail].signature;
        if(id>=program_.signatures.size()) {
            reject("ABI function has no actual declared signature");return nullptr;
        }
        const auto& sig=program_.signatures[id];
        const bool provider=provider_&&provider_->function==symbol_&&symbol==symbol_;
        if(provider&&(external||allocation_||program_.target!=target_model::Target::Linux||
           program_.pointer_type()!=Type::pointer(8)||s.metadata.linkage!=ir_model::LLM_DEFAULT||
           s.metadata.binding!=ir_model::SBM_STRONG||sig.parameter_count!=2||
           sig.result!=Type::scalar(TypeKind::Void))) {
            reject("selected provider own ABI signature outside exact Course boundary");return nullptr;
        }
        const bool pair_return=integer_pair(sig.result,sig.boundary.result_classes);
        if(parser_&&!parser_member(*parser_,symbol)) {
            reject("parser ABI symbol outside checked role set");return nullptr;
        }
        const bool bytes=arithmetic_&&arithmetic_->byte_domain;
        const bool small=bytes&&byte_result(sig);
        if(sig.parameter_count>kMaxParameters||
           sig.first_parameter>program_.parameters.size()||
           sig.parameter_count>program_.parameters.size()-sig.first_parameter||
           (!pair_return&&!small&&!((parser_||bytes||(external&&alloc))&&sig.result==Type::pointer(8))&&!closed_scalar(sig.result,true))||
           sig.boundary.arity!=ir_model::CAM_FIXED||
           sig.boundary.returns!=ir_model::CRM_DEFAULT||(sig.boundary.noalias_result&&!alloc)||
           sig.boundary.this_return||(!pair_return&&!small&&sig.boundary.result_classes)||
           sig.boundary.result_shape!=ir_model::AggregateShape{}||sig.boundary.result_shape.reserved) {
            reject("ABI signature outside fixed direct scalar boundary");return nullptr;
        }
        if(external&&(s.metadata.linkage!=ir_model::LLM_C||s.metadata.binding==ir_model::SBM_INTERNAL||
           s.metadata.binding==ir_model::SBM_WEAK||program_.functions[s.detail].body||
           sig.boundary.unwind!=ir_model::CUM_NO||sig.parameter_count!=1||
           sig.result!=(alloc?Type::pointer(8):Type::scalar(TypeKind::Void))||
           program_.parameters[sig.first_parameter].type!=(alloc?Type::scalar(TypeKind::I64):Type::pointer(8)))) {
            reject("provisional allocation ABI lacks exact selected fixed C declaration");return nullptr;
        }
        if(!work(sig.parameter_count+1))return nullptr;
        if(arithmetic_&&!arithmetic_signature(symbol,sig)) {
            reject("arithmetic ABI owner or fixed parameter contract differs");return nullptr;
        }
        uint32_t pair_count=0,pair_mask=0;
        for(uint32_t i=0;i<sig.parameter_count;++i) {
            const auto& p=program_.parameters[sig.first_parameter+i];
            if(integer_pair(p.type,p.classes)) {
                const auto slot=i+pair_count;
                if(slot>=5||p.pass!=ir_model::PPM_DIRECT||p.object_bytes||
                   p.alias!=ir_model::PALM_DEFAULT||p.shape!=ir_model::AggregateShape{}||p.shape.reserved) {
                    reject("two-INTEGER ABI parameter pass, shape or register exhaustion");return nullptr;
                }
                pair_mask|=reg_bit(kArgGprs[slot])|reg_bit(kArgGprs[slot+1]);
                ++pair_count;continue;
            }
            const bool borrow=p.type==Type::pointer(8)&&p.pass==ir_model::PPM_BY_ADDRESS&&
                (p.object_bytes==1||p.object_bytes==4);
            // arithmetic_signature already checked the exact position, pass
            // mode and extent, including the private aggregate helper.
            const bool output=arithmetic_&&p.type==Type::pointer(8);
            // parser_unit checks every position, object extent and pass
            // mode of each role before any boundary can be consulted.
            const bool parser_address=(parser_||forward_)&&p.type==Type::pointer(8);
            const bool release_pointer=external&&!alloc&&i==0&&p.type==Type::pointer(8)&&
                p.pass==ir_model::PPM_DIRECT&&!p.object_bytes;
            const bool provider_result=provider&&i==0&&p.type==Type::pointer(8)&&
                p.pass==ir_model::PPM_INDIRECT_RESULT&&p.alias==ir_model::PALM_EXCLUSIVE_RESULT&&p.object_bytes==24;
            const bool selected_p0=candidate_&&candidate_->first_parameter(program_,machine_,symbol_,symbol,id,i,p);
            if((provider&&i==0&&!provider_result)||
               (provider&&i==1&&(p.type!=Type::scalar(TypeKind::I64)||p.pass!=ir_model::PPM_DIRECT||p.object_bytes))||
               (!provider_result&&!selected_p0&&!borrow&&!release_pointer&&!output&&!parser_address&&(!closed_scalar(p.type)||p.pass!=ir_model::PPM_DIRECT||p.object_bytes))||
               (!provider_result&&!selected_p0&&p.alias!=ir_model::PALM_DEFAULT)||p.classes||
               p.shape!=ir_model::AggregateShape{}||p.shape.reserved) {
                reject("ABI parameter outside fixed direct scalar boundary");return nullptr;
            }
        }
        // Independent expected SysV integer envelope; never re-run the
        // producer classifier. Exact incoming/outgoing actual facts below
        // must agree with this narrow known convention.
        const uint32_t regs=std::min(sig.parameter_count,6u);
        if(pair_count||pair_return) {
            if(allocation_||provider_||candidate_||program_.target!=target_model::Target::Linux||
               program_.pointer_type()!=Type::pointer(8)||sig.parameter_count+pair_count>6) {
                reject("two-INTEGER ABI outside register-only Linux x64 boundary");return nullptr;
            }
            pair_frame_=true;
        }
        // Parameter counters are logical arguments. Register parts count
        // hardware locations and include a second slot for each pair.
        uint32_t mask=0;
        for(uint32_t i=0;i<regs+pair_count;++i)mask|=reg_bit(kArgGprs[i]);
        const uint32_t stack=sig.parameter_count-regs;
        auto inserted=boundaries_.emplace(symbol,Boundary{&sig,mask,regs,stack,stack*8,pair_count,pair_mask,pair_return});
        return &inserted.first->second;
    }
    void count_arguments(const Boundary& b) {
        out_.parameter_checks+=b.signature->parameter_count;
        out_.register_arguments+=b.reg_count;
        out_.stack_arguments+=b.stack_count;
        out_.stack_argument_bytes+=b.stack_bytes;
    }
    bool check_entry(const Boundary& b) {
        const auto& sig=*b.signature;
        if(machine_.symbol!=symbol_||machine_.word_bytes!=8||machine_.variadic||
           !machine_.record_abi_calls||machine_.return_type!=sig.result||
           machine_.params.size()!=sig.parameter_count||machine_.parts.size()!=sig.parameter_count+b.pair_count)
            return reject("actual selected ABI entry signature or parameter count mismatch");
        uint32_t slot=0;
        for(uint32_t i=0;i<sig.parameter_count;++i) {
            const auto& p=program_.parameters[sig.first_parameter+i];
            const auto& actual=machine_.params[i];
            const bool pair=p.type.is_object(),reg=i<b.reg_count;
            if(actual.name!=p.name||actual.type!=p.type||actual.first_part!=slot||actual.part_count!=(pair?2u:1u))
                return reject("actual incoming ABI parameter part count or first position mismatch");
            for(uint32_t n=0;n<actual.part_count;++n,++slot) {
                const auto& part=machine_.parts[slot];
                if(part.type!=(pair?TypeKind::I64:p.type.kind())||part.reg!=(reg?kArgGprs[slot]:kNoReg)||
                   part.stack!=(reg?0:static_cast<int32_t>(16+8*(i-6))))
                    return reject("actual incoming ABI parameter register, stack slot or width mismatch");
            }
        }
        const bool returns=sig.result.kind()!=TypeKind::Void;
        if(machine_.return_part_count!=(b.pair_return?2:returns?1:0)||
           (returns&&(machine_.return_parts[0].reg!=RAX||machine_.return_parts[0].stack!=0||
                      machine_.return_parts[0].type!=(b.pair_return||byte_result(sig)?TypeKind::I64:sig.result.kind())))||
           (b.pair_return&&(machine_.return_parts[1].reg!=RDX||machine_.return_parts[1].stack||
                            machine_.return_parts[1].type!=TypeKind::I64)))
            return reject("actual ABI return location or payload width mismatch");
        // Fixed frame shape with actual callee-save reservation. RBP is a
        // saveable value register only when the producer omits its frame
        // pointer. Physical save/restore semantics beyond this plan remain
        // the emitter's obligation, not inferred from this mask.
        const uint32_t allowed=kCalleeSavedGprs|(machine_.omit_frame_pointer?reg_bit(RBP):0);
        const auto saves=std::popcount(machine_.preserve_mask);
        if(machine_.preserve_mask&~allowed||machine_.stack_size%16||
           (saves&&(int64_t(machine_.preserve_offset)!=-int64_t(machine_.stack_size)||
                    machine_.stack_size<8u*static_cast<unsigned>(saves)))||
           (!saves&&machine_.preserve_offset!=0)||machine_.aligned_base)
            return reject("actual ABI callee-save frame plan outside fixed SysV scope");
        count_arguments(b);++out_.return_checks;
        return true;
    }
    bool check_plans() {
        if(machine_.abi_calls.size()>kWorkLimit)return reject("ABI outgoing plan resource limit");
        if(provider_&&!machine_.abi_calls.empty())return reject("selected provider own ABI has outgoing plans");
        if(allocation_&&symbol_==allocation_->function&&
           (allocation_->allocate==allocation_->release||machine_.abi_calls.size()!=2))
            return reject("provisional allocation needs exactly two selected outgoing ABI plans");
        for(const auto& call:machine_.abi_calls) {
            if(!work())return false;
            const auto* b=boundary(call.symbol);
            if(!b)return false;
            const bool returns=b->signature->result.kind()!=TypeKind::Void;
            if(call.return_type!=b->signature->result.kind()||
               call.return_part_count!=(b->pair_return?2:returns?1:0)||
               call.return_register!=(returns?RAX:kNoReg)||
               call.argument_mask!=b->mask||call.stack_bytes!=b->stack_bytes)
                return reject("actual selected outgoing ABI call plan mismatches target signature");
            if(allocation_&&symbol_==allocation_->function&&
                (!allocation_boundary(call.symbol)||planned_.count(call.symbol)))
                return reject("provisional allocation ABI has extra or duplicate planned call");
            ++planned_[call.symbol];
        }
        return true;
    }
    bool frame_home(const Operand& op) const {
        return op.kind==OperandKind::Mem&&op.reg==kFrame&&op.index==kNoReg&&op.scale==1&&
               op.symbol==lowir::kNoId&&op.disp<=-8&&op.disp%8==0&&int64_t(op.disp)>=-int64_t(machine_.stack_size);
    }
    bool pair_move(PairKind kind,uint32_t at,Reg first,Reg second) {
        const bool load=kind==PairKind::Return||kind==PairKind::Argument;
        if(at<block_first_||at>=block_end_||block_end_-at<2)
            return reject("two-INTEGER transfer crosses MIR block boundary");
        int32_t home=0;
        for(unsigned n=0;n<2;++n) {
            const auto& inst=machine_.insts[at+n];
            const auto& mem=inst.ops[load?1:0];
            const auto& reg=inst.ops[load?0:1];
            if(inst.op!=(load?Op::Load:Op::Store)||inst.type!=TypeKind::I64||inst.nops!=2||
               !frame_home(mem)||reg.kind!=OperandKind::Reg||reg.reg!=(n?second:first)||
               (n&&mem.disp!=home+8))
                return reject("two-INTEGER ABI requires adjacent fixed-frame GPR halves");
            if(!n)home=mem.disp;
        }
        if(!pair_homes_.count(home))
            return reject("two-INTEGER transfer lacks typed frame home");
        auto& pairs=out_.transfers.pairs;
        if(!pairs.empty()) {
            const auto& last=pairs.back();
            if(last.instruction+(last.kind==PairKind::Copy?1:2)>at)
                return reject("overlapping two-INTEGER transfer witnesses");
        }
        pairs.push_back({kind,at,home,0,first,second});
        return true;
    }
    bool entry_pairs(const Boundary& b) {
        if(!b.pair_count)return true;
        uint32_t at=block_first_;
        if(arithmetic_&&arithmetic_owners_.at(symbol_).role==Role::PairOutput&&
           at!=block_end_&&saved_move(machine_.insts[at],RDI))++at;
        for(const auto& param:machine_.params)if(param.type.is_object()) {
            const auto first=param.first_part;
            if(!pair_move(PairKind::Entry,at,kArgGprs[first],kArgGprs[first+1]))return false;
            const auto& pairs=out_.transfers.pairs;
            const auto binding=pair_inputs_.find(pairs.back().home);
            if(binding==pair_inputs_.end()||binding->second!=param.name)
                return reject("two-INTEGER incoming home does not bind this parameter");
            for(std::size_t n=0;n+1<pairs.size();++n) {
                const int64_t d=int64_t(pairs[n].home)-pairs.back().home;
                if(d>-16&&d<16)return reject("two-INTEGER incoming parameter homes overlap");
            }
            at+=2;
        }
        return true;
    }
    bool outgoing_pairs(const Boundary& b,const Inst& inst) {
        if(!b.has_pairs())return true;
        if(inst.op==Op::TailJump||inst.eh||(narrow_arguments(inst)&b.pair_mask)||
           instruction_-block_first_<b.pair_count*2)
            return reject("two-INTEGER ABI call lacks complete fixed GPR sites");
        // The actual call plan only stores the first return register. The
        // immediately following pair stores independently witness RDX.
        uint32_t at=instruction_-b.pair_count*2;
        if(arithmetic_&&arithmetic_owners_.at(inst.ops[0].symbol).role==Role::PairOutput) {
            if(at==block_first_)return reject("missing trailing output argument");
            --at; // final MOV of the exact owner pointer is checked separately
        }
        for(unsigned slot=0;slot<6;++slot)if(b.pair_mask&reg_bit(kArgGprs[slot])) {
            if(slot==5)return reject("two-INTEGER outgoing argument has no second register");
            if(!pair_move(PairKind::Argument,at,kArgGprs[slot],kArgGprs[slot+1]))return false;
            at+=2;++slot;
        }
        return !b.pair_return||pair_move(PairKind::Result,instruction_+1,RAX,RDX);
    }
    bool check_return(const Inst& inst,const Boundary& own) {
        if(arithmetic_&&arithmetic_->byte_domain&&byte_result(*own.signature)) {
            if(inst.nops||inst.type!=TypeKind::Void||inst.flags||instruction_-block_first_<4||
               instruction_+1!=machine_.insts.size())return reject("small record return payload differs");
            ++out_.return_checks;return true;
        }
        if(own.pair_return) {
            if(inst.nops||inst.type!=TypeKind::Void||(inst.flags&~MF_FRAMELESS)||
               instruction_-block_first_<2||instruction_+1!=machine_.insts.size())
                return reject("two-INTEGER return needs final fixed RAX/RDX loads");
            if(!pair_move(PairKind::Return,instruction_-2,RAX,RDX))return false;
            ++out_.return_checks;return true;
        }
        const auto type=own.signature->result.kind();
        const bool returns=type!=TypeKind::Void;
        // Ret carries the actual source GPR for the emitter's move into RAX;
        // the register does not have to be RAX at this stage.
        if(inst.type!=type||inst.nops!=((returns||provider_)?1:0)||
           (provider_&&(inst.ops[0].kind!=OperandKind::Reg||inst.ops[0].reg!=RAX))||
           (returns&&(inst.ops[0].kind!=OperandKind::Reg||!is_gpr(inst.ops[0].reg)||inst.ops[0].reg==RSP))||
           (inst.flags&~MF_FRAMELESS))
            return reject("actual MIR return payload shape or width mismatch");
        ++out_.return_checks;return true;
    }
    bool check_call(const Inst& inst,const Boundary& own,uint32_t area,const std::vector<unsigned>& stores) {
        if(inst.nops!=1||inst.type!=TypeKind::Void||inst.ops[0].kind!=OperandKind::Symbol||
           inst.ops[0].disp||inst.ops[0].access!=SymbolAccess::Direct||
           (inst.flags&~(MF_UNWIND_NO|MF_COLD))|| (inst.sub&0xc0))
            return reject("unsupported indirect or nondefault MIR call boundary");
        const auto target=inst.ops[0].symbol;
        if(allocation_&&symbol_==allocation_->function&&
           (!allocation_boundary(target)||inst.op!=Op::Call||!(inst.flags&MF_UNWIND_NO)))
            return reject("provisional allocation has nonselected or potentially unwinding actual call");
        const auto* b=boundary(target);
        if(!b)return false;
        auto planned=planned_.find(target);
        if(planned==planned_.end()||!planned->second||inst.aux!=b->mask||inst.aux2!=b->stack_bytes||
           (narrow_arguments(inst)&~b->mask))
            return reject("actual final MIR call differs from selected outgoing ABI plan");
        const auto raw=b->stack_bytes;
        if(area!=((raw+15u)&~15u)||stores.size()!=area/8)
            return reject("actual final MIR outgoing stack reservation mismatch");
        for(uint32_t i=0;i<b->stack_count;++i) {
            const auto& param=program_.parameters[b->signature->first_parameter+6+i];
            const auto width=scalar_payload(param.type.kind());
            // Payload width (or a full eightbyte slot) must have been
            // written at its real outgoing position. No missing slots,
            // truncated scalar, overlapping stores or nonargument padding.
            if(stores[i]!=width&&stores[i]!=8)
                return reject("actual final MIR outgoing stack argument store width or position mismatch");
        }
        for(uint32_t i=b->stack_count;i<stores.size();++i)
            if(stores[i])return reject("actual final MIR writes nonargument ABI stack padding");
        if(inst.op==Op::TailJump) {
            if(raw||b->signature->result!=own.signature->result)
                return reject("actual tail call stack or return boundary mismatch");
            ++out_.return_checks;
        }
        if(!work(b->signature->parameter_count+1))return false;
        if(allocation_boundary(target)) {
            if(target==allocation_->allocate)++allocation_calls_;else ++release_calls_;
            if(allocation_calls_>1||release_calls_>1)return reject("duplicate provisional allocation ABI call");
        }
        if(!outgoing_pairs(*b,inst))return false;
        --planned->second;
        out_.transfers.calls.push_back({instruction_,target,inst.op==Op::TailJump});
        count_arguments(*b);++out_.calls;++out_.return_checks;
        return true;
    }
    bool check_mir(const Boundary& own) {
        if(machine_.insts.size()>kWorkLimit||machine_.blocks.size()>kWorkLimit)
            return reject("native Strict ABI MIR resource limit");
        if(provider_&&(machine_.blocks.size()!=1||machine_.blocks[0].first||
           machine_.blocks[0].count!=machine_.insts.size()||machine_.insts.empty()||
           machine_.insts.back().op!=Op::Ret))
            return reject("selected provider own ABI requires one complete returning MIR block");
        if(provider_)if(const char* error=check_native_source_result_echo_mir(machine_))return reject(error);
        if(pair_frame_) {
            if(!machine_.stack_size||machine_.stack_size>(1u<<20)||(!arithmetic_&&machine_.preserve_mask)||
               machine_.shrink_wrapped||machine_.eh_records_pushed||machine_.blocks.empty())
                return reject("two-INTEGER requires a bounded fixed frame without register saves");
            if(!work(machine_.bindings.size()))return false;
            for(const auto& site:machine_.bindings)if(site.type==Type::object(16,3)) {
                pair_homes_.insert(site.offset);
                if(site.kind==BindingKind::ParamSlot&&!pair_inputs_.emplace(site.offset,site.name).second)
                    return reject("duplicate two-INTEGER incoming frame binding");
            }
            out_.transfers.frame_bytes=machine_.stack_size;
        }
        uint64_t prior_end=0;
        std::size_t exit_checks=0;
        std::vector<unsigned> stores;
        for(const auto& block:machine_.blocks) {
            if(block.first<prior_end||block.first>machine_.insts.size()||
               block.count>machine_.insts.size()-block.first)
                return reject("actual ABI MIR block instruction bounds");
            prior_end=uint64_t(block.first)+block.count;
            block_first_=block.first;block_end_=static_cast<uint32_t>(prior_end);
            if(&block==&machine_.blocks.front()&&!entry_pairs(own))return false;
            uint32_t area=0;bool called=false;stores.clear();
            for(uint32_t i=0;i<block.count;++i) {
                instruction_=block.first+i;
                const auto& inst=machine_.insts[instruction_];
                if(!work())return false;
                if(inst.nops>3)return reject("ABI MIR operand count outside actual instruction");
                // Owner writeback is not a frame copy. On the arithmetic
                // route arithmetic_mir checks the exact reference protocol.
                if(pair_frame_&&inst.op==Op::CopyBytes&&!(arithmetic_&&inst.ops[0].is_reg())) {
                    const auto& dst=inst.ops[0];const auto& src=inst.ops[1];
                    const int64_t delta=int64_t(dst.disp)-src.disp;
                    if(inst.nops!=2||inst.flags||inst.aux!=16||inst.aux2!=8||!frame_home(dst)||
                       !frame_home(src)||dst.disp> -16||src.disp> -16||(delta>-16&&delta<16)||
                       !pair_homes_.count(src.disp)||!pair_homes_.count(dst.disp))
                        return reject("two-INTEGER copy requires disjoint 16-byte frame homes");
                    out_.transfers.pairs.push_back({PairKind::Copy,instruction_,src.disp,dst.disp,0,0});
                }
                // The actual outgoing area is opened/restored by fixed
                // RSP immediate adjustments in this profile. No dynamic
                // stack operation or unproved cross-block argument area.
                if((inst.op==Op::Sub||inst.op==Op::Add)&&inst.nops==2&&
                   inst.ops[0].kind==OperandKind::Reg&&inst.ops[0].reg==RSP) {
                    if(pair_frame_)return reject("two-INTEGER frame cannot move for a stack call");
                    const auto& delta=inst.ops[1];
                    if(inst.type!=TypeKind::I64||delta.kind!=OperandKind::Imm||
                       delta.imm<=0||delta.imm>8*kMaxParameters||delta.imm%16)
                        return reject("actual outgoing stack adjustment outside fixed aligned boundary");
                    const auto bytes=static_cast<uint32_t>(delta.imm);
                    if(inst.op==Op::Sub) {
                        if(area)return reject("nested actual outgoing stack reservation");
                        area=bytes;called=false;stores.assign(area/8,0);
                    } else {
                        if(bytes!=area||!called)return reject("actual outgoing stack restoration mismatch");
                        area=0;called=false;stores.clear();
                    }
                } else if(inst.op==Op::Store&&inst.nops==2&&
                          inst.ops[0].kind==OperandKind::Mem&&inst.ops[0].reg==RSP) {
                    const auto& dst=inst.ops[0];
                    const auto width=store_width(inst.type);
                    if(!area||called||!width||dst.index!=kNoReg||dst.symbol!=lowir::kNoId||
                       dst.disp<0||dst.disp%8||static_cast<uint32_t>(dst.disp)>=area||
                       stores[static_cast<uint32_t>(dst.disp)/8])
                        return reject("actual outgoing ABI stack store has no unique fixed slot");
                    stores[static_cast<uint32_t>(dst.disp)/8]=width;
                } else if(inst.op==Op::Call||inst.op==Op::TailJump) {
                    if(provider_)return reject("selected provider own ABI has outgoing transfer");
                    if(called||!check_call(inst,own,area,stores)) {
                        if(out_.unsupported.empty())reject("multiple actual calls in one outgoing area");
                        return false;
                    }
                    if(area)called=true;
                    if(inst.op==Op::TailJump)++exit_checks;
                } else if(inst.op==Op::Ret) {
                    if(area||!check_return(inst,own)) {
                        if(out_.unsupported.empty())reject("return with open outgoing ABI stack area");
                        return false;
                    }
                    ++exit_checks;
                    if(provider_&&(exit_checks!=1||i+1!=block.count))
                        return reject("selected provider own ABI has extra return");
                } else if(inst.op==Op::StackAlloc||inst.op==Op::StackSave||inst.op==Op::StackRestore||
                          inst.op==Op::VaStart||inst.op==Op::VaArg||inst.op==Op::Asm||
                          inst.op==Op::FRet||inst.op==Op::IndirectJump) {
                    return reject("unsupported dynamic ABI stack or transfer operation");
                }
            }
            if(area)return reject("outgoing ABI stack reservation crosses actual MIR block boundary");
        }
        instruction_=kNoInstruction;
        if(!exit_checks)return reject("actual ABI function has no checked return or tail boundary");
        return true;
    }
public:
    Check(const lowir::Program& p,uint32_t symbol,const Function& f,const NativeStrictAllocationAbiIdentity* allocation,
          const NativeStrictExpectedProviderAbiIdentity* provider,const NativeProgramCandidateAbiBoundary* candidate,
          const NativeStrictArithmeticAbi* arithmetic)
        :program_(p),machine_(f),symbol_(symbol),allocation_(allocation),provider_(provider),candidate_(candidate),arithmetic_(arithmetic){}
    NativeStrictAbiResult run(const ParserContracts* parser=nullptr,const NativeStrictParserForward* forward=nullptr) {
        parser_=parser;forward_=forward;
        if(forward_&&(parser_||arithmetic_||allocation_||provider_||candidate_||
                       !forward_unit(program_,*forward_)||symbol_!=forward_->lowir->caller)) {
            reject("invalid parser forwarder ABI roles, signatures or provider");return std::move(out_);
        }
        if(parser_&&(arithmetic_||allocation_||provider_||candidate_||
                     !parser_unit(program_,*parser_)||!parser_member(*parser_,symbol_))) {
            reject("invalid or mixed parser ABI roles");return std::move(out_);
        }
        if(provider_&&(provider_->function!=symbol_||allocation_)) {
            reject("selected provider own ABI identity differs");return std::move(out_);
        }
        if(candidate_&&(!candidate_->observed()||provider_||allocation_)) {
            reject("selected candidate ABI boundary identity differs");return std::move(out_);
        }
        if(arithmetic_&&!arithmetic_unit()) {
            reject("arithmetic numeric owner set or target differs");return std::move(out_);
        }
        const auto* own=boundary(symbol_);
        if(own&&check_entry(*own)&&check_plans()&&check_mir(*own)&&(!arithmetic_||arithmetic_mir())) {
            if(allocation_&&symbol_==allocation_->function&&
               (allocation_calls_!=1||release_calls_!=1))reject("provisional allocation ABI plan and actual calls differ");
            else if(forward_&&!forward_mir(program_,*forward_->lowir,machine_,out_.transfers))
                reject("parser forwarder changed one of its exact arguments, direct call or return");
            else if(parser_&&!ParserMir(program_,*parser_,machine_,out_.transfers).run())
                reject("selected parser MIR differs from exact roles, operands or LowIR call sites");
            else if(out_.calls!=machine_.abi_calls.size())
                reject("selected outgoing ABI plan lacks final MIR call");
            else {
                out_.transfers.owner=symbol_;
                ++out_.functions;
            }
        }
        return std::move(out_);
    }
};
}
NativeStrictAbiResult ValidateNativeStrictParserAbi(const lowir::Program& program,uint32_t symbol,
    const Function& function,const cxc::gpu_compile::NativeParserContracts& parser) {
    return Check(program,symbol,function,nullptr,nullptr,nullptr,nullptr).run(&parser);
}
#include "native/object/native_strict_parser_binding.inc"
#include "native/object/native_strict_parser_forward_binding.inc"
NativeStrictAbiResult ValidateNativeStrictAbi(const lowir::Program& program,uint32_t symbol,
                                                const Function& function,const NativeStrictAllocationAbiIdentity* allocation,
                                                const NativeStrictExpectedProviderAbiIdentity* provider,
                                                const NativeProgramCandidateAbiBoundary* candidate,
                                                const NativeStrictArithmeticAbi* arithmetic) {
    return Check(program,symbol,function,allocation,provider,candidate,arithmetic).run();
}
}
