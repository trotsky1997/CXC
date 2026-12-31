// SPDX-License-Identifier: Apache-2.0
// Independent readback for the fixed, acyclic O0 Course shape. Match
// retained bytes to the checked MIR operands, not to an emitter hash or a
// function-name list. Only the exact guarded dispatch sequence can consume
// in-range table data. The general decoder continues to refuse indirect JMP.
class ArithmeticReadback {
    using K=lowir::TypeKind;
    using Role=NativeStrictArithmeticRole;
    const MachineFunctionRange& range_;
    const NativeStrictArithmeticPlan& p_;
    const std::vector<uint8_t>& text_;
    const std::vector<const Relocation*>& relocs_;
    const std::unordered_map<uint32_t,const MachineFunctionRange*>& symbols_;
    NativeStrictMachineResult& out_;
    std::size_t& ri_;
    std::size_t calls_=0;
    const ObjectFile& object_;
    std::size_t addresses_=0;
    uint64_t at_,end_,tables_=0;
    uint32_t reserve_=0;
    struct Edge {uint32_t block;int64_t target;};
    std::vector<Edge> edges_;
    std::vector<uint64_t> starts_;
    std::vector<uint32_t> canonical_;

    bool byte(unsigned b) {
        if(at_>=end_||text_[at_]!=b)return false;
        ++at_;return true;
    }
    bool field(uint64_t value,unsigned count) {
        for(unsigned j=0;j<count;++j)if(!byte(uint8_t(value>>(8*j))))return false;
        return true;
    }
    bool saved(bool restore) {
        for(unsigned i=0;i<16;++i) {
            const unsigned reg=restore?i:15-i;
            if(!(p_.preserve_mask&(1u<<reg)))continue;
            ++out_.instructions;
            if((reg>=8&&!byte(0x41))||!byte((restore?0x58:0x50)+(reg&7)))return false;
        }
        return true;
    }
    bool prologue() {
        const unsigned save_bytes=8u*std::popcount(p_.preserve_mask);
        if(save_bytes>p_.stack_size||p_.stack_size%16||!byte(0x55)||
           !byte(0x48)||!byte(0x89)||!byte(0xe5))return false;
        out_.instructions+=2;
        reserve_=p_.stack_size-save_bytes;
        if(reserve_) {
            const bool small=reserve_<=127;
            ++out_.instructions;
            if(!byte(0x48)||!byte(small?0x83:0x81)||!byte(0xec)||!field(reserve_,small?1:4))return false;
        }
        return saved(false);
    }
    // Only canonical GPR, unindexed fixed-frame or proven reference
    // addresses. SIB is admitted solely for the R12 base without index.
    bool form(unsigned op,unsigned reg,const Operand& rm,bool wide,bool force_rex=false) {
        const bool direct=rm.is_reg();
        const unsigned base=rm.reg==kFrame?RBP:rm.reg;
        if(reg>15||base>15||(!direct&&!rm.is_mem()))return false;
        const unsigned rex=0x40|(wide?8:0)|(reg>=8?4:0)|(base>=8?1:0);
        if((rex!=0x40||force_rex)&&!byte(rex))return false;
        if(op>255&&!byte(op>>8))return false;
        ++out_.instructions;
        if(!byte(op&255))return false;
        const int32_t d=rm.disp;
        const unsigned low=base&7;
        const unsigned mode=direct?3:!d&&low!=5?0:d>=-128&&d<=127?1:2;
        if(!byte((mode<<6)|((reg&7)<<3)|low))return false;
        if(!direct&&low==4&&!byte(0x24))return false;
        return mode==1?field(d,1):mode==2?field(d,4):true;
    }
    bool immediate(Reg reg,int64_t value) {
        if(!value)return form(0x33,reg,Operand::make_reg(reg),false);
        const bool wide=uint64_t(value)>UINT32_MAX;
        ++out_.instructions;
        return (!(wide||reg>=8)||byte((wide?0x48:0x40)+(reg>=8)))&&
               byte(0xb8+(reg&7))&&field(value,wide?8:4);
    }
    bool store(const Operand& a,const Operand& x,K type) {
        const bool wide=type==K::I64,small=type==K::U8;
        if(!a.is_mem()||(!wide&&!small&&type!=K::U32))return false;
        if(x.is_reg())return form(small?0x88:0x89,x.reg,a,wide,small&&x.reg>=4);
        if(!x.is_imm())return false;
        if(small)return p_.identity.role==Role::ByteRecord&&uint64_t(x.imm)<=255&&
                        form(0xc6,0,a,false)&&field(x.imm,1);
        if(x.imm>=INT32_MIN&&x.imm<=INT32_MAX)
            return form(0xc7,0,a,wide)&&field(x.imm,4);
        return wide&&immediate(R11,x.imm)&&form(0x89,R11,a,true);
    }
    bool compare(const Operand& a,const Operand& x,K type) {
        const bool wide=type==K::I64;
        if(type==K::U32&&x.is_imm()&&!x.imm&&a.is_reg())return form(0x85,a.reg,a,false);
        if(!wide&&type!=K::U8)return false;
        if(x.is_reg())return wide&&form(0x39,x.reg,a,true);
        if(!x.is_imm())return false;
        const bool force=!wide&&a.is_reg()&&a.reg>=4;
        if(!x.imm&&a.is_reg())return form(wide?0x85:0x84,a.reg,a,wide,force);
        if(!wide)return x.imm>=0&&x.imm<=255&&form(0x80,7,a,false,force)&&field(x.imm,1);
        if(x.imm>=-128&&x.imm<=127)return form(0x83,7,a,true)&&field(x.imm,1);
        if(x.imm>=INT32_MIN&&x.imm<=INT32_MAX)return form(0x81,7,a,true)&&field(x.imm,4);
        return immediate(R11,x.imm)&&form(0x39,R11,a,true);
    }
    bool alu(unsigned opcode,const Operand& a,const Operand& x) {
        if(!a.is_reg())return false;
        if(x.is_reg())return form(opcode,x.reg,a,true);
        if(x.is_mem())return form(opcode+2,a.reg,x,true);
        return x.is_imm()&&(x.imm<INT32_MIN||x.imm>INT32_MAX)&&
               immediate(R11,x.imm)&&form(opcode,R11,a,true);
    }
    bool scalar(const Inst& i) {
        const auto& a=i.ops[0];const auto& x=i.ops[1];
        switch(i.op) {
        case Op::Not:return i.nops==1&&a.is_reg()&&form(0xf7,2,a,true);
        case Op::Div:return i.nops==1&&a.is_reg()&&form(0xf7,6,a,true);
        case Op::Setcc:return i.nops==1&&a.is_reg()&&i.sub<16&&form(0x0f90+i.sub,0,a,false,a.reg>=4);
        case Op::Zext:
            if(i.nops!=1||!a.is_reg())return false;
            return i.type==K::U32?form(0x8b,a.reg,a,false):
                   i.type==K::U8&&form(0x0fb6,a.reg,a,false,a.reg>=4);
        default:break;
        }
        if(i.nops!=2)return false;
        switch(i.op) {
        case Op::Mov:
            return a.is_reg()&&(x.is_imm()?immediate(a.reg,x.imm):x.is_reg()&&form(0x8b,a.reg,x,true));
        case Op::Movzx:return a.is_reg()&&x.is_reg()&&form(0x0fb6,a.reg,x,false,x.reg>=4);
        case Op::Lea:return a.is_reg()&&x.is_mem()&&form(0x8d,a.reg,x,true);
        case Op::Load:
            if(i.type==K::U16&&a.is_reg()&&x.is_mem())return form(0x0fb7,a.reg,x,false);
            return a.is_reg()&&x.is_mem()&&(i.type==K::I64||i.type==K::U32||i.type==K::U8)&&
                   form(i.type==K::U8?0x0fb6:0x8b,a.reg,x,i.type==K::I64);
        case Op::Store:return store(a,x,i.type);
        case Op::Cmp:return compare(a,x,i.type);
        case Op::Shl:
            if(a.is_reg()&&a.reg==R11&&x.is_imm()&&x.imm==32&&p_.identity.role==Role::ByteRecord)
                return form(0xc1,4,a,true)&&byte(32);
            [[fallthrough]];
        case Op::Shr:return a.is_reg()&&form(0xd3,i.op==Op::Shl?4:5,a,true);
        case Op::CopyBytes:
            if(i.aux==6&&i.aux2==1&&p_.identity.role==Role::ByteScalar)
                return x.is_mem()&&a.is_mem()&&form(0x8b,R11,x,false)&&form(0x89,R11,a,false)&&
                       form(0x0fb7,R11,x.displaced(4),false)&&byte(0x66)&&form(0x89,R11,a.displaced(4),false);
            // Frame-to-frame, frame-to-owner and private-address-to-owner.
            return form(0x0f10,7,x.is_reg()?Operand::make_mem(x.reg,0):x,false)&&
                   form(0x0f11,7,a.is_reg()?Operand::make_mem(a.reg,0):a,false);
        default:break;
        }
        if(i.type!=K::I64)return false;
        switch(i.op) {
        case Op::Imul:return a.is_reg()&&x.is_reg()&&form(0x0faf,a.reg,x,true);
        case Op::Add:case Op::Sub:
            if(a.is_reg()&&a.reg==RSP&&x.is_imm()&&x.imm==16)
                return form(0x83,i.op==Op::Add?0:5,a,true)&&byte(16);
            return alu(i.op==Op::Add?0x01:0x29,a,x);
        case Op::Or:return alu(0x09,a,x);
        case Op::And:return alu(0x21,a,x);
        case Op::Xor:return alu(0x31,a,x);
        default:return false;
        }
    }
    bool address(const Inst& i,uint32_t index) {
        // Only a source-bound return of a private immutable byte string
        // emits this relocation. Table LEAs have no symbol relocation.
        if(p_.identity.role!=Role::ByteText||addresses_>=p_.addresses.size()||ri_>=relocs_.size()||
           i.nops!=2||!i.ops[0].is_reg()||i.ops[0].reg!=RAX)return false;
        const auto& expected=p_.addresses[addresses_++];
        const auto& fix=*relocs_[ri_++];
        if(expected.instruction!=index||expected.symbol!=i.ops[1].symbol||
           fix.type!=R_X86_64_PC32||fix.offset!=at_+3||fix.addend!=-4||
           !fix.symbol||fix.symbol>=object_.symbols.size())return false;
        const auto& data=object_.symbols[fix.symbol];
        if(data.type!=SymbolType::Object||data.binding!=Binding::Local||
           data.visibility!=Visibility::Default||!data.section||data.section>=object_.sections.size()||
           !data.size||expected.name!=object_.symbol_name(fix.symbol))return false;
        const auto& sec=object_.sections[data.section];
        if(sec.kind!=SectionKind::Rodata||sec.group!=kNoGroup||!sec.relocations.empty()||
           !fits(data.value,data.size,sec.bytes.size())||sec.bytes[data.value+data.size-1]||
           !byte(0x48)||!byte(0x8d)||!byte(0x05)||!field(0,4))return false;
        ++out_.instructions;return true;
    }
    bool direct(const Inst& i,uint32_t index) {
        if(calls_==range_.transfers.calls.size()||calls_>=p_.call_sites.size()||ri_>=relocs_.size())return false;
        const auto& call=range_.transfers.calls[calls_++];
        const auto& fix=*relocs_[ri_++];
        const auto target=symbols_.find(fix.symbol);
        if(target==symbols_.end()||fix.type!=R_X86_64_PLT32||fix.addend!=-4||
           fix.offset!=at_+1||call.tail||call.object_symbol!=fix.symbol||
           call.target!=target->second->lowir_symbol||call.instruction!=index||
           i.ops[0].symbol!=call.target||call.lowir_instruction!=p_.call_sites[calls_-1]||
           !byte(0xe8)||!field(0,4))return false;
        ++out_.instructions;++out_.branch_checks;return true;
    }
    bool branch(uint32_t label,unsigned condition=16) {
        if(at_>=end_||condition>16)return false;
        Decoded d;
        const bool jump=condition==16;
        if(!Decoder(text_,at_,end_,false).run(d)||
           d.transfer!=(jump?Transfer::Jump:Transfer::Conditional))return false;
        if(!jump&&text_[at_]!=0x70+condition&&
           !(text_[at_]==0x0f&&text_[at_+1]==0x80+condition))return false;
        edges_.push_back({label,int64_t(d.next)+d.relative});
        at_=d.next;++out_.instructions;++out_.branch_checks;return true;
    }
    bool dispatch(const Inst& inst) {
        const unsigned index=inst.ops[0].reg;
        if(inst.aux>=p_.jump_targets.size()||!inst.aux2||
           inst.aux2>p_.jump_targets.size()-inst.aux)return false;
        const uint64_t table=tables_+4u*inst.aux;
        // lea table(%rip), %r11; movsxd (%r11,index,4), %r10;
        // add %r11,%r10; jmp *%r10. No other indirect jump is valid.
        if(index>=16||index==RSP||index==R11||!byte(0x4c)||!byte(0x8d)||!byte(0x1d)||
           !field(table-at_-4,4)||!byte(index>=8?0x4f:0x4d)||!byte(0x63)||!byte(0x14)||
           !byte(0x83+8*(index&7))||!byte(0x4d)||!byte(0x01)||!byte(0xda)||
           !byte(0x41)||!byte(0xff)||!byte(0xe2))return false;
        out_.instructions+=4;++out_.jump_tables;
        for(uint32_t j=0;j<inst.aux2;++j) {
            const auto label=p_.jump_targets[inst.aux+j];
            if(label>=p_.blocks.size())return false;
            const auto pos=table+j*4;
            uint32_t disp=0;
            for(unsigned k=0;k<4;++k)disp|=uint32_t(text_[pos+k])<<(k*8);
            edges_.push_back({label,int64_t(table)+int32_t(disp)});
        }
        out_.branch_checks+=inst.aux2;out_.table_entries+=inst.aux2;
        return true;
    }
    // Forward-only MIR was checked before freezing. Resolve chains of
    // jump-only blocks once. A conditional followed by a jump may be
    // inverted only when the original taken edge is physical fallthrough.
    bool body() {
        if(p_.blocks.empty()||p_.blocks.size()>512||p_.insts.empty()||p_.insts.size()>4096)return false;
        const uint32_t n=uint32_t(p_.blocks.size());
        starts_.assign(n+1,0);canonical_.resize(n+1);
        canonical_[n]=n;
        for(uint32_t b=n;b-->0;) {
            const auto& block=p_.blocks[b];
            if(!block.count||!fits(block.first,block.count,p_.insts.size()))return false;
            for(uint32_t j=0;j<block.count;++j) {
                const auto& op=p_.insts[block.first+j];
                if((op.op==Op::Jmp||op.op==Op::Jcc)&&
                   (op.ops[0].symbol<=b||op.ops[0].symbol>=n))return false;
            }
            const auto& i=p_.insts[block.first];
            const bool thread=b&&block.count==1&&i.op==Op::Jmp;
            canonical_[b]=thread?canonical_[i.ops[0].symbol]:b;
        }
        for(uint32_t b=0;b<n;++b) {
            if(canonical_[b]!=b)continue;
            const auto& block=p_.blocks[b];
            const uint32_t limit=block.first+block.count;
            uint32_t next=b+1;
            while(next<n&&canonical_[next]!=next)++next;
            starts_[b]=at_;
            for(uint32_t k=block.first;k<limit;++k) {
                const auto& inst=p_.insts[k];
                const auto& a=inst.ops[0];
                switch(inst.op) {
                case Op::Jmp:
                    if(k+1!=limit||(canonical_[a.symbol]!=next&&!branch(a.symbol)))return false;
                    break;
                case Op::Jcc:
                    if(inst.sub>=16)return false;
                    if(k+2==limit&&p_.insts[k+1].op==Op::Jmp&&canonical_[a.symbol]==next) {
                        if(!branch(p_.insts[k+1].ops[0].symbol,inst.sub^1))return false;
                        ++k;
                    } else if(!branch(a.symbol,inst.sub))return false;
                    break;
                case Op::Mov:
                    if(inst.ops[1].kind==OperandKind::Symbol) {
                        if(!address(inst,k))return false;
                    } else if(!scalar(inst))return false;
                    break;
                case Op::Call:if(!direct(inst,k))return false;break;
                case Op::Ret:
                    if(k+1!=limit)return false;
                    if(inst.nops&&a.reg!=RAX&&!form(0x8b,RAX,a,inst.type==K::I64))return false;
                    if(next!=n&&!branch(n))return false;
                    break;
                case Op::JumpTable:if(!dispatch(inst))return false;break;
                default:if(!scalar(inst))return false;
                }
            }
        }
        starts_[n]=at_;
        for(const auto& edge:edges_)
            if(edge.target!=int64_t(starts_[canonical_[edge.block]]))return false;
        return p_.insts.back().op==Op::Ret;
    }
    bool pairs() {
        const auto& actual=range_.transfers.pairs;
        if(actual.size()!=p_.pairs.size()||
           range_.transfers.frame_bytes!=(actual.empty()?0:p_.stack_size))return false;
        for(std::size_t i=0;i<actual.size();++i) {
            const auto& a=actual[i];const auto& b=p_.pairs[i];
            if(a.kind!=b.kind||a.instruction!=b.instruction||a.home!=b.home||
               a.destination!=b.destination||a.first!=b.first||a.second!=b.second)return false;
            switch(a.kind) {
            case PairKind::Entry:++out_.pair_entries;break;
            case PairKind::Argument:++out_.pair_arguments;break;
            case PairKind::Result:++out_.pair_results;break;
            case PairKind::Return:++out_.pair_returns;break;
            case PairKind::Copy:++out_.pair_copies;break;
            }
        }
        return true;
    }
public:
    ArithmeticReadback(const MachineFunctionRange& r,const Section& s,
        const std::vector<const Relocation*>& relocs,std::size_t& ri,
        const std::unordered_map<uint32_t,const MachineFunctionRange*>& symbols,
        NativeStrictMachineResult& out,const ObjectFile& object)
        :range_(r),p_(*r.transfers.arithmetic),text_(s.bytes),relocs_(relocs),
         symbols_(symbols),out_(out),ri_(ri),object_(object),at_(r.offset),end_(r.offset+r.size){}
    uint64_t offset() const {return at_;}
    bool run() {
        if(p_.jump_targets.size()>4096)return false;
        const auto size=p_.jump_targets.size()*4u;
        if(size>range_.size)return false;
        tables_=end_-size;
        if(!pairs()||!prologue()||!body()||!saved(true)||!byte(reserve_?0xc9:0x5d)||!byte(0xc3))return false;
        out_.instructions+=2;out_.code_bytes+=at_-range_.offset;
        if(size) {
            if(tables_%4||at_>tables_||tables_-at_>3)return false;
            out_.table_padding_bytes+=tables_-at_;
            while(at_<tables_)if(!byte(0xcc))return false;
        }
        if(at_!=tables_||addresses_!=p_.addresses.size()||calls_!=range_.transfers.calls.size()||calls_!=p_.call_sites.size()||
           (ri_<relocs_.size()&&relocs_[ri_]->offset<end_))return false;
        ++out_.functions;++out_.transfer_plan_checks;
        out_.direct_transfer_checks+=calls_;
        ++out_.arithmetic_functions;
        out_.aggregate_entries+=p_.identity.role==Role::Aggregate;
        out_.word_outputs+=p_.identity.role==Role::WordOutput;
        out_.pair_outputs+=p_.identity.role==Role::PairOutput;
        out_.aggregate_calls+=p_.aggregate_calls;
        out_.output_copies+=p_.output_copies;
        out_.output_stores+=p_.output_stores;
        out_.unsigned_divisions+=p_.identity.divisions;
        out_.left_shifts+=p_.identity.left_shifts;
        out_.right_shifts+=p_.identity.right_shifts;
        return true;
    }
};
