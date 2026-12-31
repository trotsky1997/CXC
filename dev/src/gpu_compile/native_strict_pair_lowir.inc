// SPDX-License-Identifier: Apache-2.0
// Compiled once in lowir_slot_init_partitions.cpp. The private transfer
// interface cannot be used to mark unchecked instructions as discharged.
namespace {
using namespace lowir;

constexpr uint32_t pair_work_limit=32768;
constexpr unsigned pair_classes=unsigned(ir_model::OC_STATED)|ir_model::EB_INTEGER|(ir_model::EB_INTEGER<<2);
Type pair_type() {return Type::object(16,3);}
Type pair_bool() {return Type::scalar(TypeKind::U8);}
Type pair_word() {return Type::scalar(TypeKind::I64);}

bool pair_boundary(const Program& p,SymbolId id,const NativePairFunction& f,const NativePairContracts& table) {
    if(id>=p.symbols.size()||f.source==kNoId||f.signature>=p.signatures.size()||
       f.parameters.empty()||f.parameters.size()>3||f.calls.size()>pair_work_limit)return false;
    const auto& sym=p.symbols[id];
    if(sym.kind!=SymbolKind::FunctionDefinition||sym.detail>=p.functions.size())return false;
    const auto& fn=p.functions[sym.detail];
    const auto& sig=p.signatures[f.signature];
    if(fn.signature!=f.signature||!fn.body||fn.body->parameter_count!=f.parameters.size()||
       sig.parameter_count!=f.parameters.size()||sig.first_parameter>p.parameters.size()||
       sig.parameter_count>p.parameters.size()-sig.first_parameter||
       sig.boundary.arity!=ir_model::CAM_FIXED||sig.boundary.returns!=ir_model::CRM_DEFAULT||
       sig.boundary.noalias_result||sig.boundary.this_return||
       sig.boundary.result_shape!=ir_model::AggregateShape{}||sig.boundary.result_shape.reserved)
        return false;
    if(f.result==kNoId) {
        if(sig.result!=pair_bool()||sig.boundary.result_classes)return false;
    } else if(!table.records.count(f.result)||sig.result!=pair_type()||
              sig.boundary.result_classes!=pair_classes)return false;
    for(uint32_t i=0;i<sig.parameter_count;++i) {
        const auto& arg=p.parameters[sig.first_parameter+i];
        if(!table.records.count(f.parameters[i])||arg.type!=pair_type()||arg.classes!=pair_classes||
           arg.pass!=ir_model::PPM_DIRECT||arg.alias!=ir_model::PALM_DEFAULT||arg.object_bytes||
           arg.shape!=ir_model::AggregateShape{}||arg.shape.reserved)return false;
    }
    return true;
}

bool pair_identities(const Program& p,const NativePairContracts& table) {
    if(p.target!=target_model::Target::Linux||p.pointer_type()!=Type::pointer(8)||
       table.records.empty()||table.records.size()>256||table.functions.empty()||table.functions.size()>256)
        return false;
    for(const auto& [id,r]:table.records)
        if(id==kNoId||r.bytes!=16||r.alignment!=8||r.first_offset||r.second_offset!=8||
           r.first_field==kNoId||r.second_field==kNoId||r.first_field==r.second_field||
           (r.layout!=NativePairLayout::u64_u64&&r.layout!=NativePairLayout::u64_bool))return false;
    std::unordered_set<uint32_t> functions;
    for(const auto& [id,f]:table.functions)
        if(!functions.insert(f.source).second||!pair_boundary(p,id,f,table))return false;
    return true;
}

enum class PairRole : uint8_t { unknown,parameter,argument,result,output };
struct PairSlot {
    PairRole role=PairRole::unknown;
    uint32_t record=kNoId,first=kNoId;
    bool consumed=false;
    // Only a whole copy or two field-preserving stores may initialize
    // compiler-created by-value argument and return storage.
    uint32_t copied_from=kNoId,revision=0,copied_revision=0;
    unsigned written=0;
};
struct PairAddress {
    SlotId owner=kNoId;
    // A root may be read as the first field. A projected offset zero may
    // never be promoted back to a root for a whole-object copy.
    unsigned member=0;
    bool projected=false;
    uint32_t revision=0;
    bool valid()const {return owner!=kNoId;}
};

class PairLowering {
    const FunctionBody& b_;
    const NativePairFunction& f_;
    const NativePairContracts& table_;
    NativePairEffects totals_;
    ClosedScalarAliases aliases_;
    std::vector<PairTransfer> transfers_;
    std::vector<LowirObjectFieldRegion> regions_;
    std::vector<PairSlot> slots_;
    std::vector<PairAddress> addresses_,loaded_;
    std::vector<uint32_t> position_,calls_;
    std::vector<bool> boolean_,materialized_;
    std::vector<InstId> order_;
    InstId id_=kNoId;
    const char* failure_="invalid pair body";
    bool fail(const char* why) {failure_=why;return false;}
    bool temp(Value v)const {return v.is(ValueKind::Temp)&&v.index<b_.temps.size();}
    bool placed(const Instruction& i,Type type)const {
        return i.result>=b_.parameter_count&&i.result<b_.temps.size()&&
            b_.temps[i.result].def==id_&&b_.temps[i.result].type==type;
    }
    bool number(Value v)const {
        return (v.is(ValueKind::Integer)&&v.index<b_.literals.size())||
               (temp(v)&&b_.temps[v.index].type.is_integer());
    }
    bool boolean(Value v)const {
        if(temp(v))return boolean_[v.index];
        return v.is(ValueKind::Integer)&&v.index<b_.literals.size()&&
            !b_.literals[v.index].high&&b_.literals[v.index].low<=1;
    }
    PairAddress address(Value v)const {
        return temp(v)?addresses_[v.index]:PairAddress{};
    }
    bool own(SlotId slot,PairRole role,uint32_t record) {
        if(slot>=slots_.size()||b_.slots[slot].type!=pair_type()||slots_[slot].role!=PairRole::unknown)
            return fail("pair storage is missing, reused or has the wrong extent");
        slots_[slot].role=role;slots_[slot].record=record;
        return true;
    }
    bool layout() {
        const auto n=b_.instructions.size();
        if(!n||n>pair_work_limit||b_.temps.size()>2*pair_work_limit||b_.temps.size()<b_.parameter_count||
           b_.slots.size()>512||b_.layout.empty()||b_.layout.size()>4096||b_.blocks.size()!=b_.layout.size()||
           b_.pointer_bytes!=8||!b_.code_labels.empty()||!b_.argument_facts.empty()||
           b_.operands.size()>2*pair_work_limit||b_.literals.size()>2*pair_work_limit)
            return fail("pair body exceeds fixed scope or resource limits");
        for(uint32_t p=0;p<b_.parameter_count;++p)
            if(b_.temps[p].def!=kNoId||b_.temps[p].type!=pair_type())return fail("pair parameter temp differs");
        slots_.resize(b_.slots.size());
        addresses_.resize(b_.temps.size());loaded_.resize(b_.temps.size());
        boolean_.assign(b_.temps.size(),false);materialized_.assign(b_.temps.size(),false);
        transfers_.resize(n);position_.assign(n,kNoId);calls_.assign(n,kNoId);
        aliases_.address.assign(n,false);aliases_.field_access.assign(n,kNoId);
        aliases_.proved_calls.assign(n,false);aliases_.borrowed_load.assign(n,false);
        aliases_.call_reads.resize(n);aliases_.read_owner.assign(n,kNoId);
        for(const auto& edge:f_.calls) {
            const auto target=table_.functions.find(edge.target);
            if(edge.instruction>=n||calls_[edge.instruction]!=kNoId||
               b_.instructions[edge.instruction].op!=Opcode::Call||target==table_.functions.end()||
               target->second.source!=edge.source_target)return fail("pair source call identity differs");
            calls_[edge.instruction]=edge.target;
        }
        std::vector<uint32_t> rank(b_.blocks.size(),kNoId);
        for(uint32_t i=0;i<b_.layout.size();++i) {
            const auto block=b_.layout[i];
            if(block>=rank.size()||rank[block]!=kNoId)return fail("invalid pair layout");
            rank[block]=i;
        }
        std::vector<bool> reached(rank.size(),false);reached[0]=true;
        for(uint32_t i=0;i<b_.layout.size();++i) {
            if(!reached[i])return fail("unreachable pair block");
            const auto& block=b_.blocks[b_.layout[i]];
            for(id_=block.first;;) {
                if(id_>=n||position_[id_]!=kNoId)return fail("invalid pair instruction chain");
                position_[id_]=i;order_.push_back(id_);
                const auto& ins=b_.instructions[id_];
                if(ins.extra_count&&ins.op!=Opcode::Call)return fail("unsupported extra pair operand");
                if(id_==block.last) {
                    const auto edge=[&](Value v) {
                        if(!v.is(ValueKind::Block)||v.index>=rank.size()||rank[v.index]<=i)return false;
                        reached[rank[v.index]]=true;return true;
                    };
                    if(ins.op==Opcode::Return)break;
                    if(ins.op==Opcode::Jump&&edge(ins.ops[0]))break;
                    if(ins.op==Opcode::Branch&&edge(ins.ops[1])&&edge(ins.ops[2]))break;
                    return fail("pair storage requires closed forward CFG");
                }
                if(is_terminator(ins.op))return fail("premature pair terminator");
                id_=ins.next;
            }
        }
        return order_.size()==n||fail("pair body has unowned instructions");
    }
    bool bind_call(const Instruction& i) {
        const auto symbol=calls_[id_];
        if(symbol==kNoId||i.ops[0]!=Value::symbol(symbol)||i.sub||(i.flags&~IF_SIGNATURE)||
           i.ops[1].kind!=ValueKind::None||i.ops[2].kind!=ValueKind::None)
            return fail("pair direct call lacks checked source edge");
        const auto& target=table_.functions.at(symbol);
        if(((i.flags&IF_SIGNATURE)&&i.immediate!=target.signature)||
           i.extra_count!=target.parameters.size()||i.extra_first>b_.operands.size()||
           i.extra_count>b_.operands.size()-i.extra_first||
           i.type!=(target.result==kNoId?pair_bool():pair_type())||!placed(i,i.type))
            return fail("pair direct call signature or operand extent differs");
        for(uint32_t n=0;n<i.extra_count;++n) {
            const auto arg=b_.operands[i.extra_first+n];
            if(!arg.is(ValueKind::Slot))return fail("pair argument must be distinct local storage");
            if(!own(arg.index,PairRole::argument,target.parameters[n]))return false;
        }
        if(target.result!=kNoId) {
            if(i.next>=b_.instructions.size()||b_.instructions[i.next].op!=Opcode::CopyObject||
               b_.instructions[i.next].ops[0]!=Value::temp(i.result))
                return fail("pair call result requires immediate materialization");
            ++totals_.results;
        } else boolean_[i.result]=true;
        ++totals_.calls;totals_.arguments+=i.extra_count;
        aliases_.proved_calls[id_]=true;
        return true;
    }
    bool bind() {
        for(const auto id:order_) {
            id_=id;const auto& i=b_.instructions[id];
            const auto a=i.ops[0],d=i.ops[1];
            if(i.op==Opcode::Addr) {
                if(!a.is(ValueKind::Slot)||a.index>=slots_.size()||b_.slots[a.index].type!=pair_type()||
                   !placed(i,b_.pointer_type())||i.type!=b_.pointer_type()||i.flags||i.sub||
                   d.kind!=ValueKind::None||i.ops[2].kind!=ValueKind::None)
                    return fail("pair address is not an exact local object root");
                addresses_[i.result]={a.index,0,false};aliases_.address[id]=true;
            } else if(i.op==Opcode::Index) {
                const auto base=address(a);
                if(!base.valid()||base.projected||!placed(i,b_.pointer_type())||
                   i.type!=Type::scalar(TypeKind::I8)||i.index_bounds()!=IndexBounds::InBounds||
                   i.sub!=ir_model::IPK_FIELD||i.flags||i.ops[2].kind!=ValueKind::None||
                   !d.is(ValueKind::Integer)||d.index>=b_.literals.size()||b_.literals[d.index].high)
                    return fail("pair requires one checked, constant field projection");
                const auto offset=b_.literals[d.index].low;
                if(offset!=0&&offset!=8)return fail("pair projection enters padding or a partial field");
                addresses_[i.result]={base.owner,unsigned(offset/8),true};aliases_.address[id]=true;
            } else if(i.op==Opcode::Call) {
                if(!bind_call(i))return false;
            } else if(i.op==Opcode::CopyObject) {
                const auto dst=address(d);
                if(!temp(a)||!dst.valid()||dst.projected||i.result!=kNoId||!i.type.is_void()||
                   i.flags||i.immediate!=16||i.sub!=3||i.ops[2].kind!=ValueKind::None)
                    return fail("pair copy needs exact unmodified 16x8 extent and distinct roots");
                if(a.index<b_.parameter_count) {
                    if(position_[id]||materialized_[a.index])
                        return fail("pair parameter must start once in entry");
                    if(!own(dst.owner,PairRole::parameter,f_.parameters[a.index]))return false;
                    materialized_[a.index]=true;++totals_.inputs;
                } else if(b_.temps[a.index].type==pair_type()) {
                    const auto source=b_.temps[a.index].def;
                    if(source>=b_.instructions.size()||calls_[source]==kNoId||
                       b_.instructions[source].next!=id||materialized_[a.index])
                        return fail("pair result reused or detached from its source call");
                    const auto& target=table_.functions.at(calls_[source]);
                    if(!own(dst.owner,PairRole::result,target.result))return false;
                    materialized_[a.index]=true;
                }
            } else if(i.op==Opcode::Return) {
                if(i.flags||i.sub||i.result!=kNoId||d.kind!=ValueKind::None||i.ops[2].kind!=ValueKind::None||
                   i.type!=(f_.result==kNoId?pair_bool():pair_type()))return fail("pair return type differs");
                if(f_.result!=kNoId) {
                    if(!a.is(ValueKind::Slot)||a.index>=slots_.size())
                        return fail("pair return must use owned local storage");
                    const auto& slot=slots_[a.index];
                    const bool from_call=slot.role==PairRole::result&&slot.record==f_.result;
                    if(!from_call&&!own(a.index,PairRole::output,f_.result))return false;
                    ++totals_.returns;
                }
            }
        }
        if(totals_.inputs!=b_.parameter_count||totals_.calls!=f_.calls.size())
            return fail("pair input or source call coverage incomplete");
        for(uint32_t n=0;n<slots_.size();++n) {
            auto& slot=slots_[n];
            if(slot.role==PairRole::unknown) {
                if(b_.slots[n].type!=pair_word())return fail("unbound pair storage or nonscalar local");
                continue;
            }
            const auto& record=table_.records.at(slot.record);
            const bool padded=record.layout==NativePairLayout::u64_bool;
            slot.first=static_cast<uint32_t>(regions_.size());
            regions_.push_back({n,0,pair_word(),"first"});
            regions_.push_back({n,8,padded?pair_bool():pair_word(),"second"});
        }
        return true;
    }
    bool whole_copy(const Instruction& i) {
        const auto dst=address(i.ops[1]).owner;
        auto& slot=slots_[dst];
        auto& effects=transfers_[id_];
        const auto input=i.ops[0];
        if(address(input).owner==dst)return fail("pair copy aliases its source");
        if(slot.consumed||slot.written)return fail("pair copy overwrites existing lifetime");
        if(b_.temps[input.index].type!=pair_type()) {
            const auto source=address(input);
            if(!source.valid()||source.projected||
               slots_[source.owner].record!=slot.record||slots_[source.owner].consumed||
               (slot.role!=PairRole::argument&&slot.role!=PairRole::output))
                return fail("pair copy aliases, escapes, or changes record identity");
            effects.reads.push_back(slots_[source.owner].first);
        }
        // The existing solver kills both uninitialized-field bits. Padding
        // is transported opaquely: it has no fact and can never be loaded.
        effects.write=slot.first;slot.written=3;
        if(table_.records.at(slot.record).layout==NativePairLayout::u64_bool)++totals_.padded_copies;
        ++totals_.copies;return true;
    }
    bool memory(const Instruction& i) {
        const bool read=i.op==Opcode::Load;
        const auto storage=i.ops[read?0:1],value=i.ops[0];
        if((i.flags&~IF_TYPED)||i.sub||i.ops[2].kind!=ValueKind::None||
           (read?(!placed(i,i.type)||i.ops[1].kind!=ValueKind::None):(i.result!=kNoId||!number(value))))
            return fail("unsupported pair memory operation");
        if(storage.is(ValueKind::Slot)) {
            if(storage.index>=slots_.size()||slots_[storage.index].role!=PairRole::unknown||
               i.type!=pair_word()||(!read&&!boolean(value)))return fail("pair scalar slot is not a boolean carrier");
            if(read)boolean_[i.result]=true;
            return true;
        }
        const auto addr=address(storage);
        if(!addr.valid())return fail("pair memory lacks exact local owner");
        auto& slot=slots_[addr.owner];
        const auto field=slot.first+addr.member;
        if(slot.consumed||slot.role==PairRole::unknown||field>=regions_.size()||regions_[field].type!=i.type)
            return fail("pair field width, padding or lifetime differs");
        aliases_.field_access[id_]=field;
        if(read) {
            if(slot.role==PairRole::argument||slot.role==PairRole::output)
                return fail("pair read from a transfer-only owner");
            loaded_[i.result]=addr;
            loaded_[i.result].revision=slot.revision;
            boolean_[i.result]=i.type==pair_bool();
        } else if(slot.role==PairRole::parameter) {
            if(slot.written!=3||(i.type==pair_bool()&&!boolean(value)))
                return fail("pair member write before lifetime or noncanonical bool");
            ++slot.revision;
        } else {
            // The lowering may scalarize a whole Bits copy into two loads
            // and stores. Neither half may be synthesized or crossed.
            if((slot.role!=PairRole::argument&&slot.role!=PairRole::output)||!temp(value)||
               (slot.written&(1u<<addr.member)))return fail("pair transfer member reused");
            const auto src=loaded_[value.index];
            if(!src.valid()||src.member!=addr.member||src.owner==addr.owner||
               slots_[src.owner].record!=slot.record||slots_[src.owner].consumed||
               (slot.copied_from!=kNoId&&slot.copied_from!=src.owner))
                return fail("scalarized pair copy changes owner, type or member");
            if(src.revision!=slots_[src.owner].revision||
               (slot.copied_from!=kNoId&&slot.copied_revision!=src.revision))
                return fail("scalarized pair copy spans an owner write");
            slot.copied_from=src.owner;slot.copied_revision=src.revision;
            slot.written|=1u<<addr.member;
            if(slot.written==3)++totals_.field_copies;
        }
        return true;
    }
    bool ordinary(const Instruction& i) {
        const auto a=i.ops[0],b=i.ops[1];
        if(i.flags)return false;
        if(i.op==Opcode::Jump)
            return b.kind==ValueKind::None&&i.ops[2].kind==ValueKind::None;
        if(i.op==Opcode::Branch)return boolean(a);
        if(!placed(i,pair_word())&&!placed(i,pair_bool()))return false;
        if(!number(a)||i.ops[2].kind!=ValueKind::None)return false;
        if(i.op==Opcode::Compare) {
            if(!number(b)||!placed(i,pair_word())||(i.type!=pair_bool()&&i.type!=pair_word())||
               (i.sub!=uint8_t(ComparePredicate::Eq)&&i.sub!=uint8_t(ComparePredicate::Ne)))return false;
            boolean_[i.result]=true;return true;
        }
        if(i.op==Opcode::Binary)
            return number(b)&&i.type==pair_word()&&
                (i.sub==uint8_t(BinaryOp::And)||i.sub==uint8_t(BinaryOp::Or)||i.sub==uint8_t(BinaryOp::Xor));
        if(b.kind!=ValueKind::None)return false;
        if(i.op==Opcode::Unary)return i.type==pair_word()&&i.sub==uint8_t(UnaryOp::BitNot);
        if(i.op!=Opcode::Convert)return false;
        const auto src=convert_source_type(i);
        if(i.type==pair_bool()&&src==pair_word()&&i.sub==uint8_t(ConvertOp::Trunc)&&boolean(a)) {
            boolean_[i.result]=true;return true;
        }
        return i.type==pair_word()&&src==Type::scalar(TypeKind::I32)&&i.sub==uint8_t(ConvertOp::SExt)&&
               a.is(ValueKind::Integer);
    }
    bool effects() {
        for(const auto id:order_) {
            id_=id;const auto& i=b_.instructions[id];
            switch(i.op) {
            case Opcode::Addr:case Opcode::Index:
                if(slots_[addresses_[i.result].owner].consumed)return fail("pair address after last use");
                break;
            case Opcode::CopyObject:if(!whole_copy(i))return false;break;
            case Opcode::Load:case Opcode::Store:if(!memory(i))return false;break;
            case Opcode::Call:
                for(uint32_t n=0;n<i.extra_count;++n) {
                    auto& slot=slots_[b_.operands[i.extra_first+n].index];
                    if(slot.consumed)return fail("repeated use of pair argument");
                    transfers_[id].reads.push_back(slot.first);slot.consumed=true;
                }
                break;
            case Opcode::Return:
                if(f_.result==kNoId) {
                    if(!boolean(i.ops[0]))return fail("noncanonical pair boolean return");
                } else {
                    auto& slot=slots_[i.ops[0].index];
                    if(slot.consumed)return fail("repeated pair return");
                    transfers_[id].reads.push_back(slot.first);slot.consumed=true;
                }
                break;
            default:
                if(!ordinary(i))return fail("unsupported pair operand, pointer escape or opcode");
            }
        }
        return true;
    }
public:
    PairLowering(const FunctionBody& b,const NativePairFunction& f,const NativePairContracts& table)
        :b_(b),f_(f),table_(table){}
    LowirSlotInitPartitions run(NativePairEffects& totals) {
        if(!layout()||!bind()||!effects()) {
            LowirSlotInitPartitions refusal;
            refusal.unsupported=failure_;refusal.unsupported_inst=id_;
            return refusal;
        }
        auto result=lower_slot_init_partitions_impl(b_,&aliases_,regions_,&transfers_);
        if(result.supported())totals=totals_;
        return result;
    }
};
}

LowirSlotInitPartitions lower_native_strict_pair_partitions(
        const lowir::Program& p,lowir::SymbolId symbol,const NativePairContracts& table,NativePairEffects& totals) {
    totals={};
    const auto found=table.functions.find(symbol);
    if(found==table.functions.end()||!pair_identities(p,table)) {
        LowirSlotInitPartitions refusal;
        refusal.unsupported="invalid checked pair entity, layout or ABI boundary";
        return refusal;
    }
    const auto& b=*p.functions[p.symbols[symbol].detail].body;
    return PairLowering(b,found->second,table).run(totals);
}
