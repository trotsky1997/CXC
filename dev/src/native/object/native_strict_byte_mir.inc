// SPDX-License-Identifier: Apache-2.0
// Inside ABI Check. Caller and callee must both agree on the padded ABI
// slot. The stored six-byte record itself has no padding.
    static bool byte_result(const lowir::Signature& s) {
        return s.result==Type::object(6,0)&&s.boundary.result_classes==
               (unsigned(ir_model::OC_STATED)|ir_model::EB_INTEGER);
    }
    bool byte_signature(const NativeStrictArithmeticFunction& f,const lowir::Signature& sig) const {
        const auto& meta=program_.symbols[f.symbol].metadata;
        if(meta.linkage!=ir_model::LLM_DEFAULT||meta.visibility||meta.section||
           meta.flags!=(meta.binding==ir_model::SBM_WEAK?unsigned(lowir::SF_INLINE_HINT):0u)||
           f.divisions||f.left_shifts||f.right_shifts)return false;
        const bool helper=f.role==Role::ByteAggregate;
        const auto u8=Type::scalar(TypeKind::U8);
        const uint32_t n=sig.parameter_count;
        if(helper) {
            if(meta.binding!=ir_model::SBM_INTERNAL||meta.object||n!=7||
               sig.result!=Type::scalar(TypeKind::Void)||sig.boundary.unwind!=ir_model::CUM_NO)
                return false;
        } else if(!meta.object||(meta.binding!=ir_model::SBM_STRONG&&meta.binding!=ir_model::SBM_WEAK)||
                  !n||n>2)return false;
        for(uint32_t j=0;j<n;++j) {
            const auto& a=program_.parameters[sig.first_parameter+j];
            const bool receiver=helper&&!j;
            if(a.pass!=ir_model::PPM_DIRECT||a.object_bytes!=(receiver?6u:0u)||
               a.type!=(receiver?Type::pointer(8):u8))return false;
        }
        switch(f.role) {
        case Role::ByteAggregate:return true;
        case Role::ByteRecord:return byte_result(sig);
        case Role::ByteText:return sig.result==Type::pointer(8);
        case Role::ByteScalar:return sig.result==u8||sig.result==Type::scalar(TypeKind::U32);
        default:return false;
        }
    }
    static bool byte_mem(const Operand& op,Reg base,int32_t offset) {
        return op.is_mem()&&op.reg==base&&op.disp==offset&&op.index==kNoReg&&
               op.scale==1&&op.symbol==lowir::kNoId&&op.access==SymbolAccess::Direct;
    }
    bool byte_helper() const {
        const auto& m=machine_;
        const auto& v=m.insts;
        if(m.blocks.size()!=1||v.size()!=10||m.bindings.size()!=1||m.preserve_mask||
           m.stack_size!=16||m.bindings[0].kind!=BindingKind::ParamSlot||
           m.bindings[0].type!=Type::scalar(TypeKind::U8)||m.bindings[0].offset!=-8||
           m.bindings[0].name!=m.params[6].name||v[9].op!=Op::Ret)return false;
        for(unsigned j=0;j<9;++j) {
            const auto& i=v[j];
            if(i.nops!=2||i.flags||i.sub||i.eh||i.type!=TypeKind::U8)return false;
            const auto& a=i.ops[0];const auto& x=i.ops[1];
            if(j==0||j==7) {
                if(i.op!=Op::Load||!reg_is(a,j?R11:RAX)||
                   !(j?byte_mem(x,kFrame,-8):byte_mem(x,kFrame,16)))return false;
            } else if(i.op!=Op::Store)return false;
            else if(j==1) {
                if(!byte_mem(a,kFrame,-8)||!reg_is(x,RAX))return false;
            } else if(!byte_mem(a,RDI,j==8?5:j-2)||!reg_is(x,j==8?R11:kArgGprs[j-1]))return false;
        }
        return true;
    }

    bool byte_pack(uint32_t at,int32_t home) const {
        const auto& v=machine_.insts;
        if(at>v.size()||v.size()-at!=5)return false;
        for(unsigned j=0;j<4;++j) {
            const auto& i=v[at+j];
            if(i.nops!=2||i.flags||i.sub||i.eh)return false;
            const auto& a=i.ops[0];const auto& x=i.ops[1];
            if(j<2) {
                if(i.op!=Op::Load||i.type!=(j?TypeKind::U16:TypeKind::U32)||
                   !reg_is(a,j?R11:RAX)||!byte_mem(x,kFrame,home+int(j*4)))return false;
            } else if(i.type!=TypeKind::I64)return false;
            else if(j==2) {
                if(i.op!=Op::Shl||!reg_is(a,R11)||!x.is_imm()||x.imm!=32)return false;
            } else if(i.op!=Op::Or||!reg_is(a,RAX)||!reg_is(x,R11))return false;
        }
        return v.back().op==Op::Ret;
    }
    bool byte_argument_setup(uint32_t first,uint32_t at,uint32_t end,Reg receiver) const {
        // RDI receiver, five byte payloads, then the last byte at [rsp].
        // check_mir independently owns reservation, exact width and restore.
        if(at-first<9||at+1>=end)return false;
        const auto& v=machine_.insts;
        const auto adjusts=[](const Inst& i,Op op) {
            return i.op==op&&i.type==TypeKind::I64&&i.nops==2&&reg_is(i.ops[0],RSP)&&
                   i.ops[1].is_imm()&&i.ops[1].imm==16;
        };
        if(!adjusts(v[at+1],Op::Add)||v[at].flags!=MF_UNWIND_NO)return false;
        const auto& last=v[at-1];
        if(last.op!=Op::Store||last.type!=TypeKind::U8||last.nops!=2||
           !byte_mem(last.ops[0],RSP,0)||!reg_is(last.ops[1],R11))return false;
        unsigned mask=0;
        for(uint32_t j=at-2;j>first;--j) {
            const auto& i=v[j];
            if(i.op!=Op::Mov||i.nops!=2||!i.ops[0].is_reg()||!is_gpr(i.ops[0].reg))return false;
            const auto r=i.ops[0].reg;
            if(mask&reg_bit(r))return false;
            mask|=reg_bit(r);
            if(r==RDI) {
                if(!reg_is(i.ops[1],receiver)||!adjusts(v[j-1],Op::Sub))return false;
                unsigned needed=v[at].aux|reg_bit(R11);
                if(mask!=needed) {
                    if(j<=first+1||v[j-2].op!=Op::Load||v[j-2].type!=TypeKind::U8||
                       !v[j-2].ops[0].is_reg()||!v[j-2].ops[1].is_mem())return false;
                    const auto q=v[j-2].ops[0].reg;
                    if(!is_gpr(q)||!(v[at].aux&reg_bit(q))||q==RDI||(mask&reg_bit(q)))return false;
                    needed&=~reg_bit(q);
                }
                return mask==needed;
            }
            if(!i.ops[1].is_imm()||uint64_t(i.ops[1].imm)>255)return false;
        }
        return false;
    }

    bool byte_mir(NativeStrictArithmeticPlan& plan,const lowir::FunctionBody& body) {
        const auto& m=machine_;
        const auto& v=m.insts;
        const auto role=plan.identity.role;
        if(role==Role::ByteAggregate)return byte_helper();
        // O0 preserves these sites in emission order. A multiset would
        // silently accept exchanging the literals of two switch arms.
        std::vector<uint32_t> pending;
        for(const auto& inst:body.instructions) {
            if(inst.op==lowir::Opcode::Addr&&inst.ops[0].kind==lowir::ValueKind::Symbol) {
                if(role!=Role::ByteText||inst.sub||inst.ops[0].index>=program_.symbols.size())return false;
                pending.push_back(inst.ops[0].index);
            }
        }
        const int32_t bottom=int32_t(std::popcount(m.preserve_mask))*8-int32_t(m.stack_size);
        std::unordered_map<int32_t,Type> homes;
        if(m.bindings.size()>64||bottom< -512)return false;
        for(const auto& binding:m.bindings) {
            const auto h=binding.offset;
            if(h<bottom||h> -8||h%8||!homes.emplace(h,binding.type).second||
               (binding.type!=Type::scalar(TypeKind::I64)&&binding.type!=Type::scalar(TypeKind::U8)&&
                binding.type!=Type::object(6,0)))return false;
        }
        // Definite assignment over the selected forward CFG. A complete
        // record becomes readable only after a constructor call or a full
        // copy, never by writing one of its members or its ABI padding.
        const auto bit=[](int32_t h){return uint64_t{1}<<(-h/8-1);};
        const auto is_record=[&](int32_t h) {
            const auto it=homes.find(h);return it!=homes.end()&&it->second==Type::object(6,0);
        };
        std::vector<uint64_t> incoming(m.blocks.size(),UINT64_MAX);
        std::vector<uint8_t> reached(m.blocks.size());
        incoming[0]=0;reached[0]=1;
        uint32_t targets=0;
        Reg receiver=kNoReg;
        int32_t record=0;
        bool packed=false;
        for(uint32_t b=0;b<m.blocks.size();++b) {
            if(!reached[b])return false;
            auto ready=incoming[b];
            const auto join=[&](uint32_t dest) {
                if(dest<=b||dest>=m.blocks.size())return false;
                reached[dest]=1;incoming[dest]&=ready;
                return true;
            };
            const auto first=m.blocks[b].first,end=first+m.blocks[b].count;
            for(uint32_t i=first;i<end;++i) {
                instruction_=i;
                const auto& op=v[i];
                const auto& a=op.ops[0];const auto& x=op.ops[1];
                if(op.eh||(op.op!=Op::Call&&op.flags)||op.nops>2)return false;
                if(role==Role::ByteRecord&&op.op==Op::Load&&op.type==TypeKind::U32) {
                    if(!record||!(ready&bit(record))||end!=v.size()||!byte_pack(i,record))return false;
                    packed=true;i+=3;continue;
                }
                for(unsigned j=0;j<op.nops;++j) {
                    const auto& arg=op.ops[j];
                    if(arg.is_reg()) {
                        auto r=arg.reg;
                        if(!is_gpr(r)||r==RBP||(saved(r)&&!(m.preserve_mask&reg_bit(r))))return false;
                        if(r==RSP&&(j||(op.op!=Op::Add&&op.op!=Op::Sub)))return false;
                        if(r==receiver&&!(j&&op.op==Op::Mov&&reg_is(a,RDI)&&i+1<end&&
                           i>first&&v[i-1].op==Op::Sub&&reg_is(v[i-1].ops[0],RSP)))return false;
                    } else if(arg.is_mem()) {
                        if(!byte_mem(arg,arg.reg,arg.disp))return false;
                        if(op.op==Op::Lea&&j&&arg.reg==RDI&&reg_is(a,R10)&&
                           arg.disp<0&&arg.disp>=-255)continue;
                        if(!j&&op.op==Op::Store&&byte_mem(arg,RSP,0))continue;
                        if(arg.reg!=kFrame||arg.disp>=0||arg.disp<bottom)return false;
                        const int32_t h=arg.disp&~7;
                        const auto it=homes.find(h);
                        if(it==homes.end())return false;
                        if(op.op==Op::CopyBytes||op.op==Op::Lea) {
                            if(h!=arg.disp||!is_record(h))return false;
                        } else if(!j&&op.op==Op::Store) {
                            if(h!=arg.disp)return false;
                            if(is_record(h)) {
                                if(op.type!=TypeKind::I64||!reg_is(x,RAX)||i==first||v[i-1].op!=Op::Call||
                                   arithmetic_owners_.at(v[i-1].ops[0].symbol).role!=Role::ByteRecord)return false;
                            } else if(op.type!=it->second.kind())return false;
                            ready|=bit(h);
                        } else if((op.op==Op::Load&&j)||(op.op==Op::Cmp&&!j)) {
                            if(!(ready&bit(h)))return false;
                            if(is_record(h)) {
                                if(op.type!=TypeKind::U8||arg.disp-h>=6)return false;
                            } else if(arg.disp!=h||op.type!=it->second.kind())return false;
                        } else return false;
                    } else if(arg.kind==OperandKind::Symbol) {
                        if(!((op.op==Op::Call&&!j)||(op.op==Op::Mov&&j)))return false;
                    } else if(!arg.is_imm()&&arg.kind!=OperandKind::Label)return false;
                }

                switch(op.op) {
                case Op::Mov:
                    if(x.kind==OperandKind::Symbol) {
                        if(role!=Role::ByteText||op.nops!=2||i+2!=end||v[i+1].op!=Op::Ret||
                           !reg_is(a,RAX)||!reg_is(v[i+1].ops[0],RAX)||x.disp||
                           x.access!=SymbolAccess::Direct)return false;
                        if(plan.addresses.size()>=pending.size()||
                           pending[plan.addresses.size()]!=x.symbol)return false;
                        const auto& s=program_.symbols[x.symbol];
                        if(s.kind!=lowir::SymbolKind::GlobalDefinition||s.metadata.object||
                           s.metadata.binding!=ir_model::SBM_INTERNAL||s.metadata.storage!=ir_model::GSM_READONLY||
                           !s.name||s.name>=program_.names.size()||!program_.names.length(s.name)||
                           program_.names.length(s.name)>4096)return false;
                        std::string name="@";name.append(program_.spelling(s.name),program_.names.length(s.name));
                        if(name.find('\0')!=std::string::npos)return false;
                        plan.addresses.push_back({i,x.symbol,std::move(name)});
                    }
                    break;
                case Op::Lea:
                    if(x.reg!=kFrame) {
                        if(!x.is_mem()||x.reg!=RDI||!reg_is(a,R10)||i+3>=end||
                           v[i+3].op!=Op::JumpTable||!reg_is(v[i+3].ops[0],R10))return false;
                    } else {
                        if(role!=Role::ByteRecord||receiver!=kNoReg||b||!x.is_mem()||
                           !a.is_reg()||!saved(a.reg)||!is_record(x.disp))return false;
                        receiver=a.reg;record=x.disp;
                    }
                    break;
                case Op::CopyBytes:
                    if(role!=Role::ByteScalar||op.nops!=2||!a.is_mem()||!x.is_mem()||
                       a.disp==x.disp||op.aux!=6||op.aux2!=1||!(ready&bit(x.disp)))return false;
                    ready|=bit(a.disp);++plan.output_copies;break;
                case Op::Call: {
                    const auto callee=arithmetic_owners_.at(a.symbol).role;
                    if(callee==Role::ByteAggregate) {
                        if(!record||!byte_argument_setup(first,i,end,receiver))return false;
                        ready|=bit(record);++plan.aggregate_calls;
                    } else if(callee==Role::ByteRecord) {
                        if(role!=Role::ByteScalar||i+2>=end||v[i+1].op!=Op::Store||
                           v[i+2].op!=Op::CopyBytes||!is_record(v[i+1].ops[0].disp)||
                           v[i+1].ops[0].disp!=v[i+2].ops[1].disp)return false;
                    } else if(callee!=Role::ByteScalar||role==Role::ByteText)return false;
                    break;
                }
                case Op::Jcc:case Op::Jmp:
                    if(!join(a.symbol)||(op.op==Op::Jmp&&i+1!=end))return false;
                    break;
                case Op::JumpTable:
                    if(i-first<2||i+1!=end||!a.is_reg()||op.nops!=1||op.aux!=targets||
                       !op.aux2||op.aux2>m.jump_targets.size()-targets||
                       v[i-1].op!=Op::Jcc||v[i-1].sub!=CC_A||v[i-2].op!=Op::Cmp||
                       v[i-2].type!=TypeKind::I64||!reg_is(v[i-2].ops[0],a.reg)||
                       !v[i-2].ops[1].is_imm()||v[i-2].ops[1].imm!=int64_t(op.aux2)-1)return false;
                    for(uint32_t j=0;j<op.aux2;++j)if(!join(m.jump_targets[targets++]))return false;
                    break;
                case Op::Ret:
                    if(i+1!=end||(role==Role::ByteRecord&&!packed)||
                       (role==Role::ByteText&&(i==first||v[i-1].op!=Op::Mov||
                        v[i-1].ops[1].kind!=OperandKind::Symbol)))return false;
                    break;
                case Op::Add:case Op::Sub:if(!reg_is(a,RSP))return false;break;
                case Op::Load:case Op::Store:case Op::Cmp:case Op::Setcc:case Op::Movzx:case Op::Zext:break;
                default:return false;
                }
            }
            const auto last=v[end-1].op;
            if(last!=Op::Jmp&&last!=Op::Ret&&last!=Op::JumpTable)return false;
        }
        return targets==m.jump_targets.size()&&pending.size()==plan.addresses.size()&&
               (role==Role::ByteText)==!plan.addresses.empty()&&
               (role==Role::ByteRecord)==(packed&&plan.aggregate_calls);
    }
