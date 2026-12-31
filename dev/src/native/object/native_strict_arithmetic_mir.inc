// SPDX-License-Identifier: Apache-2.0
// Inside ABI Check. This profile is opt-in for one closed, bounded set of
// nonvariadic Course functions. It is never a general pointer exemption.
    bool arithmetic_unit() {
        if(allocation_||provider_||candidate_||program_.target!=target_model::Target::Linux||
           program_.pointer_type()!=Type::pointer(8)||arithmetic_->functions.size()>256||
           machine_.branches_laid_out||machine_.omit_frame_pointer||machine_.duplicate_epilogues||
           machine_.eh_records_pushed||machine_.shrink_wrapped||machine_.assembly||
           machine_.stack_size>65536||machine_.blocks.empty()||machine_.blocks.size()>512||
           machine_.insts.empty()||machine_.insts.size()>4096||machine_.bindings.size()>4096||
           machine_.jump_targets.size()>4096)return false;
        for(const auto& f:arithmetic_->functions) {
            if(arithmetic_->byte_domain!=(f.role>=Role::ByteScalar))return false;
            if(f.symbol>=program_.symbols.size()||
               program_.symbols[f.symbol].kind!=lowir::SymbolKind::FunctionDefinition||
               !arithmetic_owners_.emplace(f.symbol,f).second)return false;
        }
        // Only forward control flow. In particular no block may re-enter
        // a parameter spill, reference capture or fixed-register definition.
        uint32_t at=0;
        for(uint32_t b=0;b<machine_.blocks.size();++b) {
            const auto& block=machine_.blocks[b];
            if(block.first!=at||!block.count||block.count>machine_.insts.size()-at)return false;
            at+=block.count;
            for(auto i=block.first;i<at;++i) {
                const auto& inst=machine_.insts[i];
                if(inst.op==Op::Jcc||inst.op==Op::Jmp) {
                    const auto& label=inst.ops[0];
                    if(inst.nops!=1||label.kind!=OperandKind::Label||label.symbol<=b||
                       label.symbol>=machine_.blocks.size())return false;
                }
            }
        }
        return at==machine_.insts.size();
    }
    bool arithmetic_signature(uint32_t symbol,const lowir::Signature& sig) const {
        const auto fi=arithmetic_owners_.find(symbol);
        if(arithmetic_->byte_domain)return fi!=arithmetic_owners_.end()&&byte_signature(fi->second,sig);
        if(fi==arithmetic_owners_.end()||!sig.parameter_count||sig.parameter_count>6)return false;
        const auto& meta=program_.symbols[symbol].metadata;
        const auto role=fi->second.role;
        if(meta.linkage!=ir_model::LLM_DEFAULT||
           (meta.binding!=ir_model::SBM_INTERNAL&&meta.binding!=ir_model::SBM_STRONG))return false;
        const auto u8=Type::scalar(TypeKind::U8),i64=Type::scalar(TypeKind::I64);
        const auto is_pair=[](const auto& p){return integer_pair(p.type,p.classes);};
        const auto* args=&program_.parameters[sig.first_parameter];
        const auto n=sig.parameter_count;
        for(uint32_t i=0;i<n;++i) {
            const auto& p=args[i];
            if(p.type==Type::pointer(8)) {
                if(role==Role::Aggregate) {
                    if(i||p.pass!=ir_model::PPM_DIRECT||p.object_bytes!=16)return false;
                } else if((role!=Role::WordOutput&&role!=Role::PairOutput)||i+1!=n||
                   p.pass!=ir_model::PPM_BY_ADDRESS||p.object_bytes!=(role==Role::WordOutput?8u:16u))
                    return false;
            } else if(p.type!=u8&&p.type!=i64&&!is_pair(p))return false;
        }
        switch(role) {
        case Role::Value:
            return sig.result==u8||sig.result==i64||sig.result==Type::scalar(TypeKind::U32)||
                   integer_pair(sig.result,sig.boundary.result_classes);
        case Role::Aggregate:
            return meta.binding==ir_model::SBM_INTERNAL&&!meta.object&&n==3&&
                   args[0].type==Type::pointer(8)&&args[1].type==i64&&args[2].type==u8&&
                   sig.result==Type::scalar(TypeKind::Void)&&sig.boundary.unwind==ir_model::CUM_NO;
        case Role::WordOutput:
            return sig.result==u8&&n==5&&args[0].type==u8&&args[1].type==i64&&
                   args[2].type==i64&&args[3].type==u8&&args[4].type==Type::pointer(8);
        case Role::PairOutput:
            return sig.result==u8&&(n==3||n==4)&&args[0].type==u8&&is_pair(args[1])&&
                   (n==3||is_pair(args[2]))&&args[n-1].type==Type::pointer(8);
        default:return false;
        }
    }
    static bool reg_is(const Operand& op,Reg r) {return op.is_reg()&&op.reg==r;}
    static bool saved(Reg r) {return is_gpr(r)&&(kCalleeSavedGprs&reg_bit(r));}
    static bool saved_move(const Inst& i,Reg from) {
        return i.op==Op::Mov&&i.nops==2&&i.ops[0].is_reg()&&saved(i.ops[0].reg)&&reg_is(i.ops[1],from);
    }
    static bool move(const Inst& i,Reg dst,Reg src) {
        return i.op==Op::Mov&&i.nops==2&&reg_is(i.ops[0],dst)&&reg_is(i.ops[1],src);
    }
    static bool zero_move(const Inst& i,Reg dst) {
        return i.op==Op::Mov&&i.nops==2&&reg_is(i.ops[0],dst)&&i.ops[1].is_imm()&&!i.ops[1].imm;
    }
    bool arithmetic_helper() const {
        // No synthetic constructor exemption. Check the exact leaf protocol
        // including offsets, source registers and absence of padding writes.
        const auto& m=machine_;
        if(m.blocks.size()!=1||m.insts.size()!=3||m.stack_size||
           m.preserve_mask||!m.bindings.empty())return false;
        for(unsigned i=0;i<2;++i) {
            const auto& s=m.insts[i];
            if(s.op!=Op::Store||s.flags||s.nops!=2||s.type!=(i?TypeKind::U8:TypeKind::I64)||
               !s.ops[0].is_mem()||s.ops[0].reg!=RDI||s.ops[0].disp!=int(i*8)||
               !reg_is(s.ops[1],i?RDX:RSI))return false;
        }
        return m.insts[2].op==Op::Ret;
    }
    bool arithmetic_sites(NativeStrictArithmeticPlan& plan,const lowir::FunctionBody& body) {
        // At O0 neither elided calls nor a reassignment of repeated calls
        // to another LowIR instruction can discharge an owner contract.
        if(body.instructions.size()>65536||machine_.abi_calls.size()!=out_.transfers.calls.size())
            return false;
        std::unordered_set<uint32_t> sites;
        for(uint32_t j=0;j<machine_.abi_calls.size();++j) {
            const auto& call=machine_.abi_calls[j];
            auto& site=out_.transfers.calls[j];
            const auto id=call.lowir_instruction;
            if(id>=body.instructions.size()||call.symbol!=site.target||!sites.insert(id).second)return false;
            const auto& i=body.instructions[id];
            const auto* target=boundary(site.target);
            if(!target||i.op!=lowir::Opcode::Call||i.sub||i.ops[0]!=lowir::Value::symbol(site.target)||
               i.type!=target->signature->result||i.extra_count!=target->signature->parameter_count||
               i.extra_first>body.operands.size()||i.extra_count>body.operands.size()-i.extra_first||
               ((i.flags&lowir::IF_SIGNATURE)&&i.immediate!=
                program_.functions[program_.symbols[site.target].detail].signature))return false;
            site.lowir_instruction=id;plan.call_sites.push_back(id);
        }
        using B=lowir::BinaryOp;
        uint32_t calls=0,divs=0,shl=0,shr=0;
        for(const auto& i:body.instructions) {
            if(i.op==lowir::Opcode::Call)++calls;
            if(i.op!=lowir::Opcode::Binary)continue;
            const auto op=static_cast<B>(i.sub);
            if(op==B::Mod||op==B::Div||op==B::Shr)return false;
            if(op!=B::UMod&&op!=B::UDiv&&op!=B::Shl&&op!=B::UShr)continue;
            if(i.type!=Type::scalar(TypeKind::I64))return false;
            if(op==B::Shl)++shl;else if(op==B::UShr)++shr;else ++divs;
        }
        return calls==sites.size()&&divs==plan.identity.divisions&&
               shl==plan.identity.left_shifts&&shr==plan.identity.right_shifts;
    }
    bool arithmetic_mir() {
        const auto& m=machine_;
        auto plan=std::make_shared<NativeStrictArithmeticPlan>();
        plan->identity=arithmetic_owners_.at(symbol_);
        const auto role=plan->identity.role;
        const auto& s=program_.symbols[symbol_];
        const auto& body=program_.functions[s.detail].body;
        if(!body||!arithmetic_sites(*plan,*body))return reject("arithmetic sites lack exact live LowIR owners");
        plan->local=s.metadata.binding==ir_model::SBM_INTERNAL;
        if(plan->local&&!s.metadata.object)plan->name="@";
        const auto name=s.metadata.object?s.metadata.object:s.name;
        if(!program_.names.length(name)||program_.names.length(name)>4096)
            return reject("missing arithmetic object symbol spelling");
        plan->name.append(program_.spelling(name),program_.names.length(name));
        if(plan->name.find('\0')!=std::string::npos)return reject("invalid arithmetic object symbol");
        if(arithmetic_->byte_domain) {
            plan->weak=s.metadata.binding==ir_model::SBM_WEAK;
            if(!byte_mir(*plan,*body))return reject("incomplete byte record, ABI lane or text ownership");
            plan->insts=m.insts;plan->blocks=m.blocks;plan->jump_targets=m.jump_targets;
            plan->stack_size=m.stack_size;plan->preserve_mask=m.preserve_mask;
            out_.transfers.arithmetic=std::move(plan);
            instruction_=kNoInstruction;
            return true;
        }
        const auto& v=m.insts;
        const auto output=role==Role::WordOutput||role==Role::PairOutput;
        const bool helper=role==Role::Aggregate;
        if(helper&&!arithmetic_helper())return reject("aggregate helper stores or ABI registers differ");
        const uint32_t capture=role==Role::PairOutput?
            unsigned(saved_move(v[0],RDI))+2*(m.params.size()-2):3;
        Reg dest=kNoReg;
        if(output) {
            if(m.blocks[0].count<=capture||!saved_move(v[capture],m.parts.back().reg))
                return reject("reference output lacks exact incoming saved GPR");
            dest=v[capture].ops[0].reg;
            if(role==Role::WordOutput) {
                uint32_t saves=reg_bit(dest);
                for(unsigned j=0;j<capture;++j) {
                    if(!saved_move(v[j],kArgGprs[j])||saves&reg_bit(v[j].ops[0].reg))
                        return reject("word output scalar entry differs");
                    saves|=reg_bit(v[j].ops[0].reg);
                }
            }
        }
        // Verify nonoverlap for all typed pair homes, including temporaries.
        // The bottom slots of the frame are physical register saves.
        const int32_t bottom=int32_t(std::popcount(m.preserve_mask))*8-int32_t(m.stack_size);
        for(const auto h:pair_homes_)
            if(h<bottom||h> -16||h%8||pair_homes_.count(h+8))
                return reject("arithmetic pair frame aliases saves or another home");
        uint32_t divisions=0,left=0,right=0,targets=0;
        Reg aggregate=kNoReg;
        int32_t aggregate_home=0;
        uint32_t aggregate_block=0;
        for(uint32_t b=0;b<m.blocks.size();++b) {
            const auto& block=m.blocks[b];
            const auto first=block.first,end=block.first+block.count;
            for(uint32_t i=first;i<end;++i) {
                instruction_=i;
                const auto& inst=v[i];
                const auto op=inst.op;
                const auto& a=inst.ops[0];
                const auto& x=inst.ops[1];
                if(inst.eh||(op!=Op::Call&&inst.flags)||(op==Op::Call&&inst.sub))
                    return reject("unexpected arithmetic flags or unwind edge");
                for(unsigned j=0;j<inst.nops;++j) {
                    const auto& operand=inst.ops[j];
                    if(!operand.is_reg()&&!operand.is_mem())continue;
                    const Reg reg=operand.reg;
                    if(operand.is_mem()) {
                        if(operand.index!=kNoReg||operand.scale!=1||operand.symbol!=lowir::kNoId)
                            return reject("arithmetic indexed or unowned memory");
                        if(reg==kFrame) {
                            const auto width=op==Op::Lea||op==Op::CopyBytes?16u:store_width(inst.type);
                            if(!width||operand.disp<bottom||operand.disp> -int(width)||operand.disp%int(std::min(width,8u)))
                                return reject("arithmetic frame access outside fixed homes");
                            continue;
                        }
                        if(helper)continue;
                        if(op==Op::Lea&&inst.type==TypeKind::I64&&reg!=dest&&reg!=aggregate) {
                            // Fixed base bias before a dense switch. This
                            // computes an index, not a memory access.
                            if(!reg_is(a,R10)||i+3>=end||v[i+3].op!=Op::JumpTable||
                               !reg_is(v[i+3].ops[0],R10))return reject("unowned arithmetic address");
                        } else if(!output||reg!=dest||operand.disp||inst.type!=TypeKind::I64||
                           i<=capture||!((op==Op::Store&&!j)||(op==Op::Xor&&j==1)))
                            return reject("arithmetic memory lacks exact output reference");
                        else if(op==Op::Store)++plan->output_stores;
                    } else if(output&&reg==dest) {
                        if(i==capture&&j==0)continue;
                        if(op==Op::CopyBytes&&!j&&i>capture)continue;
                        if(op!=Op::Mov||j!=1||i<=capture||i+1==end||v[i+1].op!=Op::Call)
                            return reject("output register escaped or was overwritten");
                        const auto callee=arithmetic_owners_.at(v[i+1].ops[0].symbol).role;
                        if(callee!=Role::WordOutput&&callee!=Role::PairOutput)
                            return reject("output forwarded to non-output callee");
                    } else if(aggregate!=kNoReg&&reg==aggregate) {
                        if(!((op==Op::Mov&&j==1&&reg_is(a,RDI)&&i+2<end&&v[i+2].op==Op::Call)||
                             (op==Op::CopyBytes&&j==1)))
                            return reject("temporary aggregate address escaped or was overwritten");
                    }
                    if(!is_gpr(reg)||reg==RSP||reg==RBP||reg==R11||
                       (saved(reg)&&!(m.preserve_mask&reg_bit(reg))))
                        return reject("arithmetic GPR outside selected save plan");
                }
                if(op==Op::Lea&&x.is_mem()&&x.reg==kFrame) {
                    if(aggregate!=kNoReg||!a.is_reg()||!saved(a.reg)||!pair_homes_.count(x.disp)||
                       pair_inputs_.count(x.disp))return reject("aggregate initializer lacks private frame home");
                    aggregate=a.reg;aggregate_home=x.disp;aggregate_block=b;
                }
                if(op==Op::CopyBytes&&a.is_reg()) {
                    if(role!=Role::PairOutput||a.reg!=dest||inst.nops!=2||inst.aux!=16||inst.aux2!=8)
                        return reject("pair output write is not exactly one full copy");
                    if(x.is_reg()) {
                        if(!plan->aggregate_calls||x.reg!=aggregate||i==first||v[i-1].op!=Op::Call||
                           arithmetic_owners_.at(v[i-1].ops[0].symbol).role!=Role::Aggregate)
                            return reject("output write lacks preceding aggregate initializer");
                    } else if(!frame_home(x)||!pair_homes_.count(x.disp))
                        return reject("output write lacks typed fixed-frame source");
                    ++plan->output_copies;
                }
                if(op==Op::Call) {
                    const auto target=a.symbol;
                    const auto callee=arithmetic_owners_.at(target).role;
                    if(callee==Role::Aggregate) {
                        if(i-first<3||aggregate==kNoReg||plan->aggregate_calls||
                           (aggregate_block&&aggregate_block!=b)||inst.flags!=MF_UNWIND_NO||
                           !move(v[i-2],RDI,aggregate))return reject("aggregate call lacks saved temporary receiver");
                        if(role==Role::PairOutput) {
                            if(v[i-3].op!=Op::Load||v[i-3].type!=TypeKind::U8||
                               !reg_is(v[i-3].ops[0],RDX)||!zero_move(v[i-1],RSI)||i+1==end||
                               v[i+1].op!=Op::CopyBytes||!reg_is(v[i+1].ops[1],aggregate))
                                return reject("pair initializer payload or writeback differs");
                        } else if(role!=Role::Value||!m.return_type.is_object()||
                           v[i-3].op!=Op::Load||v[i-3].type!=TypeKind::U32||!reg_is(v[i-3].ops[0],RSI)||
                           !zero_move(v[i-1],RDX)||i+3>=end||v[i+3].op!=Op::Ret||
                           v[i+1].ops[1].disp!=aggregate_home)
                            return reject("aggregate initializer return does not consume its private home");
                        ++plan->aggregate_calls;
                    } else if(callee==Role::WordOutput||callee==Role::PairOutput) {
                        const auto* target_boundary=boundary(target);
                        if(!target_boundary)return false;
                        const auto last=target_boundary->reg_count+target_boundary->pair_count-1;
                        if(role!=Role::PairOutput||i==first||last>=6||!move(v[i-1],kArgGprs[last],dest))
                            return reject("call output is not forwarded from the checked reference");
                    }
                } else if(op==Op::Div) {
                    if(i-first<2||inst.type!=TypeKind::I64||!a.is_reg()||a.reg==RAX||a.reg==RDX||
                       !zero_move(v[i-1],RDX)||!reg_is(v[i-2].ops[0],RAX)||
                       !((v[i-2].op==Op::Mov&&v[i-2].ops[1].is_reg())||
                         (v[i-2].op==Op::Load&&v[i-2].type==TypeKind::I64)))
                        return reject("unsigned divide lacks exact RDX:RAX preparation");
                    ++divisions;
                } else if(op==Op::Shl||op==Op::Shr) {
                    if(i==first||inst.type!=TypeKind::I64||!a.is_reg()||a.reg==RCX||!reg_is(x,RCX)||
                       v[i-1].op!=Op::Mov||!reg_is(v[i-1].ops[0],RCX)||!v[i-1].ops[1].is_reg())
                        return reject("variable shift lacks checked count transfer");
                    if(op==Op::Shl)++left;else ++right;
                } else if(op==Op::JumpTable) {
                    if(i-first<2||i+1!=end||!a.is_reg()||inst.nops!=1||inst.aux!=targets||
                       !inst.aux2||inst.aux2>m.jump_targets.size()-targets||
                       v[i-1].op!=Op::Jcc||v[i-1].sub!=CC_A||v[i-2].op!=Op::Cmp||
                       v[i-2].type!=TypeKind::I64||!reg_is(v[i-2].ops[0],a.reg)||
                       !v[i-2].ops[1].is_imm()||v[i-2].ops[1].imm!=int64_t(inst.aux2)-1)
                        return reject("jump table lacks exact unsigned upper bound");
                    for(uint32_t n=0;n<inst.aux2;++n) {
                        auto target=m.jump_targets[targets++];
                        if(target<=b||target>=m.blocks.size())return reject("unowned jump-table block");
                    }
                }
            }
        }
        if(targets!=m.jump_targets.size()||divisions!=plan->identity.divisions||
           left!=plan->identity.left_shifts||right!=plan->identity.right_shifts||
           ((aggregate!=kNoReg)!=(plan->aggregate_calls==1))||
           (role==Role::WordOutput&&!plan->output_stores)||
           (role==Role::PairOutput&&!plan->output_copies))return reject("arithmetic checked sites or effects differ");
        plan->insts=m.insts;plan->blocks=m.blocks;plan->jump_targets=m.jump_targets;
        plan->stack_size=m.stack_size;plan->preserve_mask=m.preserve_mask;
        plan->pairs=out_.transfers.pairs;
        out_.transfers.arithmetic=std::move(plan);
        instruction_=kNoInstruction;
        return true;
    }
