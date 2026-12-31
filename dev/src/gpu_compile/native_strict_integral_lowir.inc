// SPDX-License-Identifier: Apache-2.0
// Used only in lowir_slot_init_partitions.cpp after the pair projection.
// All facts start MAY-uninitialized. Each output refers to storage distinct
// from the slot holding its pointer. The solver must discharge both.
namespace {
using namespace lowir;
using IntegralKindTag=NativeIntegralKind;

Type integral_u32() {return Type::scalar(TypeKind::U32);}
bool integral_output(IntegralKindTag kind) {
    return kind==IntegralKindTag::out_record||kind==IntegralKindTag::out_word||kind==IntegralKindTag::receiver;
}
Type integral_type(IntegralKindTag kind) {
    using K=IntegralKindTag;
    if(kind==K::boolean||kind==K::op)return pair_bool();
    if(kind==K::word)return pair_word();
    if(kind==K::u32)return integral_u32();
    if(kind==K::record)return pair_type();
    if(integral_output(kind))return Type::pointer(8);
    return Type::scalar(TypeKind::Void);
}

bool integral_boundary(const Program& p,SymbolId id,const NativeIntegralFunction& f) {
    using K=IntegralKindTag;
    if(id>=p.symbols.size()||f.source==kNoId||f.signature>=p.signatures.size()||
       f.parameters.empty()||f.parameters.size()>8||f.calls.size()>pair_work_limit)return false;
    const auto& sym=p.symbols[id];
    if(sym.kind!=SymbolKind::FunctionDefinition||sym.detail>=p.functions.size())return false;
    const auto& fn=p.functions[sym.detail];
    const auto& sig=p.signatures[f.signature];
    const auto& boundary=sig.boundary;
    if(!fn.body||f.signature!=fn.signature||fn.body->parameter_count!=f.parameters.size()||
       sig.parameter_count!=f.parameters.size()||sig.first_parameter>p.parameters.size()||
       sig.parameter_count>p.parameters.size()-sig.first_parameter||
       boundary.arity!=ir_model::CAM_FIXED||boundary.effects!=ir_model::CFXM_DEFAULT||
       boundary.returns!=ir_model::CRM_DEFAULT||boundary.noalias_result||boundary.this_return||boundary.repeatable||
       boundary.result_shape!=ir_model::AggregateShape{}||boundary.result_shape.reserved||
       boundary.result_classes!=(f.result==K::record?pair_classes:0)||sig.result!=integral_type(f.result))return false;
    if(f.aggregate) {
        if(f.result!=K::none||f.parameters.size()!=3||f.parameters[0]!=K::receiver||
           f.parameters[1]!=K::word||f.parameters[2]!=K::boolean||!f.calls.empty()||
           sym.metadata.binding!=ir_model::SBM_INTERNAL||sym.metadata.object||
           boundary.unwind!=ir_model::CUM_NO)return false;
    } else if((f.result!=K::record&&f.result!=K::boolean&&f.result!=K::word&&f.result!=K::u32)||
              boundary.unwind!=ir_model::CUM_DEFAULT)return false;
    for(unsigned i=0;i<f.parameters.size();++i) {
        const auto& a=p.parameters[sig.first_parameter+i];const auto k=f.parameters[i];
        const bool output=integral_output(k);
        if(integral_type(k).is_void()||a.type!=integral_type(k)||a.alias!=ir_model::PALM_DEFAULT||
           a.shape!=ir_model::AggregateShape{}||a.shape.reserved||a.classes!=(k==K::record?pair_classes:0)||
           a.pass!=(output&&k!=K::receiver?ir_model::PPM_BY_ADDRESS:ir_model::PPM_DIRECT)||
           a.object_bytes!=(output?(k==K::out_word?8u:16u):0u))return false;
        if(k==K::receiver&&!f.aggregate)return false;
        if(output&&!f.aggregate&&(i+1!=f.parameters.size()||f.result!=K::boolean))return false;
    }
    return true;
}

// Every definition participates. Acyclic direct edges allow a postcondition
// to be used at a call only when every callee graph also passes the solver.
bool integral_identities(const Program& p,const NativeIntegralContracts& table) {
    const auto& r=table.record;
    if(p.target!=target_model::Target::Linux||p.pointer_type()!=Type::pointer(8)||
       table.record_id==kNoId||r.layout!=NativePairLayout::u64_bool||r.bytes!=16||r.alignment!=8||
       r.first_offset!=0||r.second_offset!=8||r.first_field==kNoId||r.second_field==kNoId||
       r.first_field==r.second_field||table.functions.empty()||table.functions.size()>64||
       table.functions.size()!=p.functions.size())return false;
    std::unordered_set<uint32_t> source,details;
    std::unordered_map<SymbolId,unsigned> incoming;
    unsigned generated=0;
    for(const auto& [id,f]:table.functions) {
        if(!source.insert(f.source).second||!integral_boundary(p,id,f)||
           !details.insert(p.symbols[id].detail).second)return false;
        if(f.aggregate&&++generated>1)return false;
        incoming.emplace(id,0);
    }
    std::size_t work=pair_work_limit;
    for(const auto& [id,f]:table.functions) {
        if(f.calls.size()>work)return false;
        work-=f.calls.size();
        for(const auto& call:f.calls) {
            const auto t=table.functions.find(call.target);
            if(t==table.functions.end()||t->second.source!=call.source_target)return false;
            ++incoming.at(call.target);
        }
    }
    std::vector<SymbolId> ready;
    for(const auto& [id,n]:incoming)if(!n) {
        if(table.functions.at(id).aggregate)return false;
        ready.push_back(id);
    }
    for(std::size_t i=0;i<ready.size();++i)
        for(const auto& edge:table.functions.at(ready[i]).calls)if(!--incoming.at(edge.target))ready.push_back(edge.target);
    return ready.size()==table.functions.size();
}

class IntegralProjection {
    using K=IntegralKindTag;
    enum class Role : uint8_t { unknown,parameter,argument,aggregate,result };
    struct SlotState {
        Role role=Role::unknown;
        K kind=K::unknown;
        uint32_t region=kNoId;
        bool written=false,consumed=false,boolean=false;
    };
    struct Address {
        SlotId slot=kNoId;
        bool field=false;
        unsigned member=0;
        bool valid() const {return slot!=kNoId;}
    };
    const FunctionBody& b_;
    const NativeIntegralFunction& f_;
    const NativeIntegralContracts& table_;
    NativeIntegralEffects effects_;
    ClosedScalarAliases aliases_;
    std::vector<PairTransfer> transfers_;
    std::vector<LowirObjectFieldRegion> fields_;
    std::vector<SlotState> slots_;
    std::vector<Address> address_;
    std::vector<K> kind_;
    std::vector<SlotId> loaded_;
    std::vector<InstId> order_;
    std::vector<SymbolId> calls_;
    std::vector<unsigned> use_;
    SlotId output_=kNoId;
    InstId id_=kNoId;
    unsigned aggregate_fields_=0;
    const char* failure_="unsupported mixed integral operand or effect";
    bool fail(const char* message) {failure_=message;return false;}
    static bool none(Value v) {return v.is(ValueKind::None);}
    bool slot(Value v)const {return v.is(ValueKind::Slot)&&v.index<slots_.size();}
    bool temp(Value v)const {return v.is(ValueKind::Temp)&&v.index<kind_.size();}
    bool placed(const Instruction& i,Type type)const {
        return i.result>=b_.parameter_count&&i.result<b_.temps.size()&&
            b_.temps[i.result].def==id_&&b_.temps[i.result].type==type;
    }
    bool literal(Value v,uint64_t limit=UINT64_MAX)const {
        if(!v.is(ValueKind::Integer)||v.index>=b_.literals.size())return false;
        const auto bits=b_.literals[v.index];
        // The text reader sign-extends a negative i64 into its literal
        // record. Both representations have the same exact low word.
        return bits.low<=limit&&(!bits.high||(limit==UINT64_MAX&&bits.high==UINT64_MAX&&(bits.low>>63)));
    }
    bool boolean(Value v)const {
        return literal(v,1)||(temp(v)&&kind_[v.index]==K::boolean);
    }
    bool scalar(Value v,Type t)const {
        if(temp(v))return v.index>=b_.parameter_count&&b_.temps[v.index].type==t&&
            (kind_[v.index]==K::boolean||kind_[v.index]==K::word||kind_[v.index]==K::u32||kind_[v.index]==K::op);
        return literal(v,t==pair_word()?UINT64_MAX:t==pair_bool()?255:UINT32_MAX);
    }
    Address address(Value v) {
        if(!temp(v)||!address_[v.index].valid())return {};
        ++use_[v.index];
        return address_[v.index];
    }
    bool edge(Value v,unsigned rank,const std::vector<uint32_t>& positions,std::vector<bool>& reached) {
        if(!v.is(ValueKind::Block)||v.index>=positions.size()||positions[v.index]<=rank)return false;
        reached[positions[v.index]]=true;return true;
    }
    bool term(const Instruction& i,unsigned rank,const std::vector<uint32_t>& positions,std::vector<bool>& reached) {
        if(i.flags||i.sub||i.result!=kNoId||i.immediate)return false;
        if(i.op==Opcode::Return)return none(i.ops[1])&&none(i.ops[2])&&!i.extra_count;
        if(!i.type.is_void())return false;
        if(i.op==Opcode::Jump)return none(i.ops[1])&&none(i.ops[2])&&!i.extra_count&&edge(i.ops[0],rank,positions,reached);
        if(i.op==Opcode::Branch)return !i.extra_count&&edge(i.ops[1],rank,positions,reached)&&edge(i.ops[2],rank,positions,reached);
        if(i.op!=Opcode::Switch||!none(i.ops[2])||!i.extra_count||i.extra_count%2||i.extra_count>512||
           !edge(i.ops[1],rank,positions,reached))return false;
        bool seen[256]={};
        for(unsigned j=0;j<i.extra_count;j+=2) {
            const auto k=b_.operands[i.extra_first+j];
            if(!literal(k,255)||seen[b_.literals[k.index].low]||
               !edge(b_.operands[i.extra_first+j+1],rank,positions,reached))return false;
            seen[b_.literals[k.index].low]=true;
        }
        return true;
    }
    bool layout() {
        const auto n=b_.instructions.size();
        if(!n||n>pair_work_limit||b_.temps.size()>2*pair_work_limit||b_.temps.size()<b_.parameter_count||
           b_.slots.size()>512||b_.slots.size()<b_.parameter_count||b_.layout.empty()||b_.layout.size()>4096||
           b_.blocks.size()!=b_.layout.size()||b_.pointer_bytes!=8||!b_.code_labels.empty()||
           !b_.argument_facts.empty()||b_.operands.size()>2*pair_work_limit||b_.literals.size()>2*pair_work_limit)
            return fail("mixed integral body outside resource or layout limits");
        if(f_.aggregate&&(b_.layout.size()!=1||n!=12||b_.slots.size()!=3))
            return fail("generated aggregate requires exactly three spills and two field initializers");
        slots_.resize(b_.slots.size());kind_.assign(b_.temps.size(),K::unknown);
        loaded_.assign(b_.temps.size(),kNoId);address_.resize(kind_.size());use_.resize(kind_.size());
        transfers_.resize(n);calls_.assign(n,kNoId);
        aliases_.address.resize(n);aliases_.field_access.assign(n,kNoId);
        aliases_.proved_calls.resize(n);aliases_.borrowed_load.resize(n);
        aliases_.call_reads.resize(n);aliases_.read_owner.assign(n,kNoId);
        for(const auto& call:f_.calls) {
            if(call.instruction>=n||calls_[call.instruction]!=kNoId||
               b_.instructions[call.instruction].op!=Opcode::Call)
                return fail("mixed integral source call identity differs");
            calls_[call.instruction]=call.target;
        }
        std::vector<uint32_t> rank(b_.blocks.size(),kNoId);
        for(unsigned i=0;i<b_.layout.size();++i) {
            const auto block=b_.layout[i];
            if(block>=rank.size()||rank[block]!=kNoId)return fail("invalid integral block order");
            rank[block]=i;
        }
        std::vector<bool> reached(rank.size(),false),seen(n,false);reached[0]=true;
        unsigned switches=0;
        for(unsigned pos=0;pos<b_.layout.size();++pos) {
            const auto& block=b_.blocks[b_.layout[pos]];
            // Lowering emits an isolated fallback return after a switch
            // with an explicit default and no syntactic fallthrough.
            if(!reached[pos]) {
                if(!switches||pos+1!=b_.layout.size()||block.first>=n||block.first!=block.last||
                   b_.instructions[block.first].op!=Opcode::Return||!literal(b_.instructions[block.first].ops[0],0))
                    return fail("unreachable mixed integral block");
            }
            id_=block.first;
            for(;;) {
                if(id_>=n||seen[id_])return fail("invalid mixed integral instruction chain");
                seen[id_]=true;order_.push_back(id_);
                const auto& ins=b_.instructions[id_];
                if(ins.extra_count&&((ins.op!=Opcode::Call&&ins.op!=Opcode::Switch)||
                   ins.extra_first>b_.operands.size()||ins.extra_count>b_.operands.size()-ins.extra_first))
                    return fail("invalid mixed integral extra operands");
                if(id_==block.last) {
                    if(!term(ins,pos,rank,reached))return fail("invalid or non-forward mixed integral control flow");
                    if(ins.op==Opcode::Switch)++switches;
                    break;
                }
                if(is_terminator(ins.op))return fail("early mixed integral terminator");
                id_=ins.next;
            }
        }
        return order_.size()==n||fail("mixed integral body has unowned instructions");
    }
    bool storage() {
        for(SlotId n=0;n<slots_.size();++n) {
            const auto t=b_.slots[n].type;
            auto& at=slots_[n];
            if(n<b_.parameter_count) {
                const auto k=f_.parameters[n];
                if(t!=integral_type(k)||b_.temps[n].def!=kNoId||b_.temps[n].type!=t)
                    return fail("mixed integral parameter type or spill width differs");
                if(integral_output(k)) {
                    if(output_!=kNoId)return fail("multiple mutable referents");
                    output_=n;++effects_.outputs;
                }
                at.kind=kind_[n]=k;
                at.role=Role::parameter;
            } else if(t==pair_type())at.kind=K::record;
            else if(t==pair_bool())at.kind=K::boolean;
            else if(t==integral_u32())at.kind=K::u32;
            else if(t==pair_word())at.kind=K::word;
            else return fail("unowned pointer or unsupported integral slot type");
            if(at.kind==K::record||n==output_) {
                at.region=static_cast<uint32_t>(fields_.size());
                fields_.push_back({n,0,pair_word(),"word"});
                if(at.kind!=K::out_word)fields_.push_back({n,8,pair_bool(),"flag"});
            }
        }
        // The source ABI and the physical parameter sequence agree. Each
        // scalar is stored exactly once in entry; by-value records require
        // an address followed by one complete parameter copy.
        unsigned pos=0;
        const auto& entry=b_.blocks[b_.layout.front()];
        for(unsigned n=0;n<b_.parameter_count;++n) {
            const bool record=kind_[n]==K::record;
            if(order_.size()-pos<(record?2u:1u))return fail("missing parameter spill");
            id_=order_[pos++];
            const auto& i=b_.instructions[id_];
            if(record) {
                if(i.op!=Opcode::Addr||i.ops[0]!=Value::slot(n)||i.result==kNoId||id_==entry.last)
                    return fail("missing record parameter owner");
                id_=order_[pos++];
                const auto& copy=b_.instructions[id_];
                if(copy.op!=Opcode::CopyObject||copy.ops[0]!=Value::temp(n)||copy.ops[1]!=Value::temp(i.result))
                    return fail("record parameter copy does not preserve argument order");
                ++effects_.record_inputs;
            } else if(i.op!=Opcode::Store||i.ops[0]!=Value::temp(n)||i.ops[1]!=Value::slot(n))
                return fail("scalar or output parameter spill differs");
            if(id_==entry.last)return fail("parameter spill outside entry");
            ++effects_.inputs;
        }
        return true;
    }
    bool project_address(const Instruction& i) {
        if(!placed(i,b_.pointer_type())||i.flags||i.immediate||!none(i.ops[2]))return false;
        const auto a=i.ops[0],d=i.ops[1];
        if(i.op==Opcode::Addr) {
            if(!slot(a)||slots_[a.index].kind!=K::record||slots_[a.index].consumed||
               i.type!=b_.pointer_type()||i.sub||!none(d))return fail("address lacks owned integral record");
            address_[i.result]={a.index,false,0};
        } else {
            const auto base=address(a);
            if(!base.valid()||base.field||slots_[base.slot].consumed||slots_[base.slot].kind==K::out_word||
               i.type!=Type::scalar(TypeKind::I8)||i.index_bounds()!=IndexBounds::InBounds||
               i.sub!=ir_model::IPK_FIELD||!literal(d,8))return fail("integral projection requires an inbounds field of a root");
            const auto offset=b_.literals[d.index].low;
            if(offset!=0&&offset!=8)return fail("integral projection enters padding or a partial field");
            address_[i.result]={base.slot,true,unsigned(offset/8)};
        }
        aliases_.address[id_]=true;return true;
    }
    bool copy(const Instruction& i) {
        const auto a=i.ops[0];
        const auto dst=address(i.ops[1]);
        if(!dst.valid()||dst.field||!temp(a)||!none(i.ops[2])||i.result!=kNoId||
           !i.type.is_void()||i.flags||i.immediate!=16||i.sub!=3)
            return fail("integral copy requires exact unprojected 16x8 storage");
        auto& out=slots_[dst.slot];
        if(out.consumed||(out.kind!=K::record&&out.kind!=K::out_record))
            return fail("integral copy target does not own a record");
        auto& transfer=transfers_[id_];
        if(a.index<b_.parameter_count) {
            if(kind_[a.index]!=K::record||out.role!=Role::parameter||a.index!=dst.slot||out.written)
                return fail("integral input object copied twice or to a different owner");
        } else if(b_.temps[a.index].type==pair_type()) {
            const auto from=b_.temps[a.index].def;
            if(from>=b_.instructions.size()||calls_[from]==kNoId||b_.instructions[from].next!=id_||
               table_.functions.at(calls_[from]).result!=K::record||out.role!=Role::unknown||out.written||
               ++use_[a.index]!=1)return fail("detached or reused integral call result");
            out.role=Role::result;
        } else {
            const auto src=address(a);
            if(!src.valid()||src.field||src.slot==dst.slot)return fail("integral copy aliases or loses its source root");
            auto& in=slots_[src.slot];
            if(in.consumed||!in.written||in.kind!=K::record||
               (in.role!=Role::parameter&&in.role!=Role::aggregate&&in.role!=Role::result))
                return fail("copy source is not a live parameter or returned record");
            if(out.kind==K::out_record) {
                if(in.role!=Role::parameter)in.consumed=true;
            } else {
                if(out.role!=Role::unknown||out.written||in.role!=Role::parameter)
                    return fail("repeated or unowned integral argument copy");
                out.role=Role::argument;
            }
            transfer.reads.push_back(in.region);
        }
        transfer.write=out.region;out.written=true;++effects_.copies;return true;
    }
    bool local_memory(const Instruction& i,SlotId n,bool read) {
        auto& at=slots_[n];
        const auto value=i.ops[0];
        if(i.type!=b_.slots[n].type||at.kind==K::record)return fail("inexact integral scalar access");
        if(read) {
            if(!at.written)return fail("integral slot has no preceding store");
            if(integral_output(at.kind))address_[i.result]={n,false,0};
            else {
                kind_[i.result]=at.boolean?K::boolean:at.kind;
                loaded_[i.result]=n;
            }
            return true;
        }
        if(n<b_.parameter_count) {
            if(at.written||value!=Value::temp(n))return fail("integral parameter rebound or its address escapes");
        } else if(!scalar(value,i.type)||(at.kind==K::boolean&&!boolean(value)))
            return fail("indirect, noncanonical or untyped integral slot value");
        at.boolean=(!at.written||at.boolean)&&boolean(value);
        at.written=true;return true;
    }
    bool memory(const Instruction& i) {
        const bool read=i.op==Opcode::Load;
        const auto loc=i.ops[read?0:1];
        if((i.flags&~IF_TYPED)||i.sub||i.immediate||!none(i.ops[2])||
           (read?(!placed(i,i.type)||!none(i.ops[1])):i.result!=kNoId))
            return fail("invalid mixed integral load or store");
        if(slot(loc))return local_memory(i,loc.index,read);
        const auto addr=address(loc);
        if(!addr.valid())return fail("mixed integral memory lacks an exact owner");
        const auto& at=slots_[addr.slot];
        const auto field=at.region+addr.member;
        if(at.consumed||at.region==kNoId||field>=fields_.size()||fields_[field].type!=i.type||
           (at.kind==K::out_word?addr.field:!addr.field))
            return fail("mixed integral field width, extent or lifetime differs");
        if(read) {
            if(at.role!=Role::parameter||at.kind==K::receiver)
                return fail("read from transfer-only integral storage");
            kind_[i.result]=addr.member?K::boolean:K::word;
        } else {
            const auto a=i.ops[0];
            if(addr.slot!=output_||!scalar(a,i.type)||(addr.member&&!boolean(a)))
                return fail("invalid integral output owner or noncanonical boolean");
            if(f_.aggregate) {
                if(!temp(a)||loaded_[a.index]!=1+addr.member||aggregate_fields_!=addr.member)
                    return fail("generated aggregate does not assign the actual source fields in order");
                ++aggregate_fields_;
            }
        }
        aliases_.field_access[id_]=field;
        return true;
    }
    bool output_argument(K kind,Value arg) {
        const auto addr=address(arg);
        if(!addr.valid())return fail("mixed integral output lacks a proven reference");
        auto& at=slots_[addr.slot];
        auto& transfer=transfers_[id_];
        if(kind==K::receiver) {
            if(addr.field||at.kind!=K::record||at.role!=Role::unknown||at.written||at.consumed)
                return fail("aggregate constructor requires fresh local storage");
            at.role=Role::aggregate;at.written=true;
            transfer.write=at.region;
            ++effects_.aggregate_calls;
        } else {
            if(addr.slot!=output_||at.kind!=K::out_record||addr.member||
               (kind==K::out_word?!addr.field:addr.field))
                return fail("integral output call is not the exclusive result or its first field");
            if(kind==K::out_word)transfer.write_member=at.region;
            else transfer.write=at.region;
            ++effects_.output_calls;
        }
        return true;
    }
    bool call(const Instruction& i) {
        const auto target=calls_[id_];
        if(target==kNoId||i.ops[0]!=Value::symbol(target)||!none(i.ops[1])||!none(i.ops[2])||
           i.sub||(i.flags&~IF_SIGNATURE))return fail("mixed integral call lacks a checked direct edge");
        const auto& dest=table_.functions.at(target);
        if(((i.flags&IF_SIGNATURE)&&i.immediate!=dest.signature)||i.extra_count!=dest.parameters.size()||
           i.type!=integral_type(dest.result)||(i.type.is_void()?i.result!=kNoId:!placed(i,i.type)))
            return fail("mixed integral call signature differs");
        for(unsigned n=0;n<i.extra_count;++n) {
            const auto arg=b_.operands[i.extra_first+n];
            const auto k=dest.parameters[n];
            if(integral_output(k)) {
                if(!output_argument(k,arg))return false;
            } else if(k==K::record) {
                if(!slot(arg))return fail("mixed integral argument lacks local storage");
                auto& at=slots_[arg.index];
                if(at.role!=Role::argument||at.consumed||!at.written)
                    return fail("mixed integral argument is uninitialized or aliased");
                transfers_[id_].reads.push_back(at.region);
                at.consumed=true;
            } else if(!scalar(arg,integral_type(k))||(k==K::boolean&&!boolean(arg))||
                      (k==K::op&&(!temp(arg)||kind_[arg.index]!=K::op)))
                return fail("mixed integral scalar call argument mismatch");
            ++effects_.arguments;
        }
        if(dest.result==K::record) {
            if(i.next>=b_.instructions.size()||b_.instructions[i.next].op!=Opcode::CopyObject||
               b_.instructions[i.next].ops[0]!=Value::temp(i.result))
                return fail("returned integral record lacks immediate materialization");
        }
        if(!i.type.is_void())kind_[i.result]=dest.result;
        aliases_.proved_calls[id_]=true;++effects_.calls;return true;
    }
    bool returned(const Instruction& i) {
        const auto a=i.ops[0];
        if(i.type!=integral_type(f_.result))return fail("mixed integral return type differs");
        if(f_.aggregate) {
            if(!none(a)||aggregate_fields_!=2)return fail("incomplete aggregate field transfer");
        } else if(f_.result==K::record) {
            if(!slot(a)||slots_[a.index].role!=Role::aggregate||slots_[a.index].consumed)
                return fail("integral record return requires a constructed owner");
            transfers_[id_].reads.push_back(slots_[a.index].region);
            slots_[a.index].consumed=true;
        } else if(!scalar(a,i.type)||(f_.result==K::boolean&&!boolean(a)))
            return fail("mixed integral scalar return is not canonical");
        if(output_!=kNoId) {
            const auto& out=slots_[output_];
            if(out.kind==K::out_word)transfers_[id_].read_member=out.region;
            else transfers_[id_].reads.push_back(out.region);
            ++effects_.output_checks;
        }
        ++effects_.returns;return true;
    }
    // A value-only whitelist here closes the memory domain, not an
    // arithmetic proof. Separate signedness, divisor and count checks
    // remain mandatory, including the inputs to every call and branch.
    bool numeric(const Instruction& i) {
        const auto a=i.ops[0],b=i.ops[1];
        if(i.flags||!none(i.ops[2])||!placed(i,instruction_result_type(i,b_.pointer_type())))return false;
        switch(i.op) {
        case Opcode::Compare:
            if(i.type!=pair_word()&&i.type!=pair_bool())return false;
            if(!scalar(a,i.type)||!scalar(b,i.type))return false;
            switch(static_cast<ComparePredicate>(i.sub)) {
            case ComparePredicate::Eq:case ComparePredicate::Ne:case ComparePredicate::Ult:
            case ComparePredicate::Ule:case ComparePredicate::Uge:
                kind_[i.result]=K::boolean;return true;
            default:return false;
            }
        case Opcode::Binary:
            if(i.type!=pair_word()||!scalar(a,i.type)||!scalar(b,i.type))return false;
            switch(static_cast<BinaryOp>(i.sub)) {
            case BinaryOp::Add:case BinaryOp::Sub:case BinaryOp::Mul:case BinaryOp::UDiv:
            case BinaryOp::UMod:case BinaryOp::And:case BinaryOp::Or:case BinaryOp::Xor:
            case BinaryOp::Shl:case BinaryOp::UShr:kind_[i.result]=K::word;return true;
            default:return false;
            }
        case Opcode::Unary:
            if(i.type!=pair_word()||!scalar(a,i.type)||!none(b)||i.sub!=uint8_t(UnaryOp::BitNot))return false;
            kind_[i.result]=K::word;return true;
        case Opcode::Convert:{
            const auto src=convert_source_type(i);
            if(!none(b)||!scalar(a,src))return false;
            if(i.type==pair_word()) {
                if(!((i.sub==uint8_t(ConvertOp::SExt)&&src==Type::scalar(TypeKind::I32)&&literal(a,INT32_MAX))||
                     (i.sub==uint8_t(ConvertOp::ZExt)&&src==integral_u32())))return false;
                kind_[i.result]=K::word;return true;
            }
            if(i.sub!=uint8_t(ConvertOp::Trunc)||src!=pair_word())return false;
            if(i.type==pair_bool()&&boolean(a))kind_[i.result]=K::boolean;
            else if(i.type==integral_u32())kind_[i.result]=K::u32;
            else return false;
            return true;
        }
        default:return false;
        }
    }
    bool close() {
        for(const auto id:order_) {
            id_=id;const auto& i=b_.instructions[id];
            if(i.op!=Opcode::Index&&i.order!=MemoryOrder::Relaxed)return fail("unsupported integral memory order");
            switch(i.op) {
            case Opcode::Addr:case Opcode::Index:if(!project_address(i))return false;break;
            case Opcode::CopyObject:if(!copy(i))return false;break;
            case Opcode::Load:case Opcode::Store:if(!memory(i))return false;break;
            case Opcode::Call:if(!call(i))return false;break;
            case Opcode::Return:if(!returned(i))return false;break;
            case Opcode::Jump:break;
            case Opcode::Branch:
                if(!temp(i.ops[0])||i.ops[0].index<b_.parameter_count||!boolean(i.ops[0]))
                    return fail("noncanonical mixed integral branch condition");
                ++effects_.branches;
                break;
            case Opcode::Switch:
                if(!temp(i.ops[0])||i.ops[0].index<b_.parameter_count||kind_[i.ops[0].index]!=K::op)
                    return fail("mixed integral switch lacks an operator operand");
                ++effects_.switches;effects_.cases+=i.extra_count/2;
                break;
            default:if(!numeric(i))return fail("unsupported integral value, pointer escape or opcode");
            }
        }
        if(effects_.calls!=f_.calls.size()||!effects_.returns)
            return fail("mixed integral function or call coverage incomplete");
        for(unsigned i=0;i<slots_.size();++i) {
            const auto& at=slots_[i];
            if(at.kind==K::record&&(at.role==Role::unknown||!at.written||(at.role!=Role::parameter&&!at.consumed)))
                return fail("unowned or unconsumed mixed integral record");
        }
        for(unsigned i=b_.parameter_count;i<kind_.size();++i)
            if((address_[i].valid()||kind_[i]==K::record)&&!use_[i])
                return fail("unconsumed integral address or record operand");
        return true;
    }
public:
    IntegralProjection(const FunctionBody& b,const NativeIntegralFunction& f,const NativeIntegralContracts& table)
        :b_(b),f_(f),table_(table){}
    LowirSlotInitPartitions run(NativeIntegralEffects& totals) {
        if(!layout()||!storage()||!close()) {
            LowirSlotInitPartitions refused;
            refused.unsupported=failure_;refused.unsupported_inst=id_;
            return refused;
        }
        auto solved=lower_slot_init_partitions_impl(b_,&aliases_,fields_,&transfers_);
        if(solved.supported())totals=effects_;
        return solved;
    }
};
} // namespace

LowirSlotInitPartitions lower_native_strict_integral_partitions(
        const lowir::Program& p,lowir::SymbolId symbol,const NativeIntegralContracts& table,NativeIntegralEffects& totals) {
    totals={};
    const auto found=table.functions.find(symbol);
    if(found==table.functions.end()||!integral_identities(p,table)) {
        LowirSlotInitPartitions refused;
        refused.unsupported="invalid mixed integral source identity, closure, layout or ABI";
        return refused;
    }
    const auto& b=*p.functions[p.symbols[symbol].detail].body;
    return IntegralProjection(b,found->second,table).run(totals);
}
