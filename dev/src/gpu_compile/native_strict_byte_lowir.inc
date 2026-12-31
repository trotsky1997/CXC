// SPDX-License-Identifier: Apache-2.0
// Compiled once in lowir_slot_init_partitions.cpp beside the existing
// two-field gates. All pointer uses are confined to one exact role.
namespace {
using namespace lowir;
using ByteKind=NativeByteKind;
constexpr uint32_t byte_fields=6;
constexpr unsigned byte_classes=unsigned(ir_model::OC_STATED)|ir_model::EB_INTEGER;

Type byte_type(ByteKind k) {
    using K=ByteKind;
    if(k==K::boolean||k==K::byte)return pair_bool();
    if(k==K::u32)return integral_u32();
    if(k==K::receiver||k==K::text)return Type::pointer(8);
    if(k==K::record)return Type::object(byte_fields,0);
    return Type::scalar(TypeKind::Void);
}

bool byte_boundary(const Program& p,SymbolId id,const NativeByteFunction& f) {
    using K=ByteKind;
    if(id>=p.symbols.size()||f.source==kNoId||f.signature>=p.signatures.size()||
       f.parameters.empty()||f.parameters.size()>7||f.calls.size()>pair_work_limit||
       f.literals.size()>pair_work_limit)return false;
    const auto& sym=p.symbols[id];
    if(sym.kind!=SymbolKind::FunctionDefinition||sym.detail>=p.functions.size())return false;
    const auto& fn=p.functions[sym.detail];
    const auto& s=p.signatures[f.signature];
    const auto& b=s.boundary;
    if(!fn.body||fn.signature!=f.signature||fn.body->parameter_count!=f.parameters.size()||
       s.parameter_count!=f.parameters.size()||s.first_parameter>p.parameters.size()||
       s.parameter_count>p.parameters.size()-s.first_parameter||s.result!=byte_type(f.result)||
       b.arity!=ir_model::CAM_FIXED||b.effects!=ir_model::CFXM_DEFAULT||b.returns!=ir_model::CRM_DEFAULT||
       b.noalias_result||b.this_return||b.repeatable||b.result_shape!=ir_model::AggregateShape{}||
       b.result_shape.reserved||b.result_classes!=(f.result==K::record?byte_classes:0))return false;
    if(f.aggregate) {
        if(f.result!=K::none||f.parameters.size()!=byte_fields+1||!f.calls.empty()||
           sym.metadata.binding!=ir_model::SBM_INTERNAL||sym.metadata.object||b.unwind!=ir_model::CUM_NO)
            return false;
    } else if((f.result!=K::u32&&f.result!=K::byte&&f.result!=K::boolean&&
               f.result!=K::text&&f.result!=K::record)||b.unwind!=ir_model::CUM_DEFAULT)return false;
    if((f.result==K::text)!=!f.literals.empty())return false;
    for(unsigned i=0;i<f.parameters.size();++i) {
        const auto& a=p.parameters[s.first_parameter+i];
        const auto k=f.parameters[i];
        if(f.aggregate?k!=(i?K::byte:K::receiver):k!=K::byte)return false;
        if(a.type!=byte_type(k)||a.alias!=ir_model::PALM_DEFAULT||a.pass!=ir_model::PPM_DIRECT||
           a.shape!=ir_model::AggregateShape{}||a.shape.reserved||a.classes||
           a.object_bytes!=(k==K::receiver?byte_fields:0))return false;
    }
    return true;
}

// Require one exact scalar item per byte and a final NUL. Addresses in
// constants, interior NULs, alternate storage and writable aliases fail.
// Multiple return sites may point at the same merged immutable definition.
bool byte_literal(const Program& p,const NativeByteLiteral& site) {
    if(site.target>=p.symbols.size()||site.bytes.empty()||site.bytes.size()>4096)return false;
    const auto& s=p.symbols[site.target];
    if(s.kind!=SymbolKind::GlobalDefinition||s.detail>=p.globals.size()||s.metadata.object)return false;
    const auto& g=p.globals[s.detail];
    if(g.typed||g.init!=GlobalInit::Data||g.item_count!=site.bytes.size()+1||
       g.first_item>p.data_items.size()||g.item_count>p.data_items.size()-g.first_item)return false;
    for(unsigned j=0;j<g.item_count;++j) {
        const auto& d=p.data_items[g.first_item+j];
        const auto v=j==site.bytes.size()?0u:static_cast<unsigned char>(site.bytes[j]);
        if((!v&&j!=site.bytes.size())||d.kind!=DataItemKind::Scalar||
           d.type!=Type::scalar(TypeKind::I8)||d.constant.kind!=ValueKind::Integer||
           d.constant.float_kind!=TypeKind::Void||d.constant.bits.high||d.constant.bits.low!=v||d.amount)return false;
    }
    return true;
}

bool byte_data(const Program& p,const std::unordered_set<SymbolId>& literals) {
    std::unordered_set<uint32_t> owners;
    for(SymbolId i=0;i<p.symbols.size();++i) {
        const auto& s=p.symbols[i];const auto& m=s.metadata;
        if(s.kind==SymbolKind::FunctionDefinition)continue;
        if(s.kind!=SymbolKind::GlobalDefinition||s.detail>=p.globals.size()||
           !owners.insert(s.detail).second||m.binding!=ir_model::SBM_INTERNAL||
           m.storage!=ir_model::GSM_READONLY||m.linkage!=ir_model::LLM_DEFAULT||m.role!=ir_model::SR_NONE||
           m.visibility!=ir_model::SV_DEFAULT||m.flags||m.section||m.tls_for!=kNoId)return false;
        if(literals.contains(i))continue;
        // Named, immutable scalar definitions have independent frontend
        // and ABI checks. No address or read of one is accepted here.
        const auto& g=p.globals[s.detail];
        if(!m.object||!g.typed||g.type!=integral_u32()||g.init!=GlobalInit::Constant||
           g.constant.kind!=ValueKind::Integer||g.constant.bits.high||g.constant.bits.low>UINT32_MAX)return false;
    }
    return owners.size()==p.globals.size();
}

bool byte_identities(const Program& p,const NativeByteContracts& t) {
    const auto& r=t.record;
    if(p.target!=target_model::Target::Linux||p.pointer_type()!=Type::pointer(8)||
       !p.aliases.empty()||!p.function_bindings.empty()||p.symbols.size()>pair_work_limit||
       t.record_id==kNoId||r.bytes!=byte_fields||r.alignment!=1||r.fields.size()!=byte_fields||
       r.offsets.size()!=byte_fields||t.functions.empty()||t.functions.size()>64||
       t.functions.size()!=p.functions.size()||p.functions.size()+p.globals.size()!=p.symbols.size())return false;
    std::unordered_set<uint32_t> fields,sources,details;
    for(unsigned i=0;i<byte_fields;++i)if(r.offsets[i]!=i||r.fields[i]==kNoId||
       !fields.insert(r.fields[i]).second)return false;
    std::unordered_map<SymbolId,unsigned> incoming;
    std::unordered_set<SymbolId> literals;
    std::size_t work=pair_work_limit;
    unsigned generated=0;
    for(const auto& [id,f]:t.functions) {
        if(!sources.insert(f.source).second||!byte_boundary(p,id,f)||
           !details.insert(p.symbols[id].detail).second||f.calls.size()+f.literals.size()>work)return false;
        if(f.aggregate&&++generated>1)return false;
        work-=f.calls.size()+f.literals.size();
        for(const auto& site:f.literals) {
            if(site.bytes.size()>work||!byte_literal(p,site))return false;
            work-=site.bytes.size();literals.insert(site.target);
        }
        incoming.emplace(id,0);
    }
    if(generated!=1||!byte_data(p,literals))return false;
    for(const auto& [id,f]:t.functions)for(const auto& call:f.calls) {
        const auto it=t.functions.find(call.target);
        if(it==t.functions.end()||it->second.source!=call.source_target)return false;
        ++incoming.at(call.target);
    }
    std::vector<SymbolId> ready;
    for(const auto& [id,n]:incoming)if(!n) {
        if(t.functions.at(id).aggregate)return false;
        ready.push_back(id);
    }
    for(std::size_t i=0;i<ready.size();++i)
        for(const auto& edge:t.functions.at(ready[i]).calls)
            if(!--incoming.at(edge.target))ready.push_back(edge.target);
    return ready.size()==t.functions.size();
}

class ByteProjection {
    using K=ByteKind;
    enum class Role : uint8_t { fresh,input,scalar,result,aggregate };
    struct Storage {
        Role role=Role::fresh;
        uint32_t region=kNoId;
        bool written=false,read=false;
    };
    struct Address {
        SlotId slot=kNoId;
        unsigned field=byte_fields;
        bool root() const {return slot!=kNoId&&field==byte_fields;}
    };
    const FunctionBody& b_;
    const NativeByteFunction& f_;
    const NativeByteContracts& table_;
    NativeByteEffects effects_;
    ClosedScalarAliases aliases_;
    std::vector<PairTransfer> transfers_;
    std::vector<LowirObjectFieldRegion> fields_;
    std::vector<Storage> slots_;
    std::vector<Address> addresses_;
    std::vector<K> kinds_;
    std::vector<SlotId> loaded_;
    std::vector<unsigned> uses_;
    std::vector<SymbolId> calls_,texts_;
    std::vector<uint32_t> rank_;
    std::vector<uint64_t> incoming_;
    std::vector<bool> reached_;
    InstId id_=kNoId;
    unsigned position_=0;
    uint64_t constructed_=0;
    const char* failure_="unsupported byte operand or effect";
    bool fail(const char* why) {failure_=why;return false;}
    bool slot(Value v) const {return v.is(ValueKind::Slot)&&v.index<slots_.size();}
    bool temp(Value v) const {return v.is(ValueKind::Temp)&&v.index>=b_.parameter_count&&v.index<kinds_.size();}
    static bool none(Value v) {return v.is(ValueKind::None);}
    bool placed(const Instruction& i,Type type) const {
        return temp(Value::temp(i.result))&&b_.temps[i.result].def==id_&&b_.temps[i.result].type==type;
    }
    bool literal(Value v,uint64_t max) const {
        if(!v.is(ValueKind::Integer)||v.index>=b_.literals.size())return false;
        const auto& l=b_.literals[v.index];return !l.high&&l.low<=max;
    }
    bool scalar(Value v,K k) const {
        if(k!=K::byte&&k!=K::boolean&&k!=K::u32)return false;
        if(temp(v))return kinds_[v.index]==k&&b_.temps[v.index].type==byte_type(k);
        return literal(v,k==K::byte?255:k==K::boolean?1:UINT32_MAX);
    }
    bool truth(Value v) const {
        return temp(v)&&kinds_[v.index]==K::boolean&&
            (b_.temps[v.index].type==pair_word()||b_.temps[v.index].type==pair_bool());
    }
    Address address(Value v) {
        if(!temp(v)||addresses_[v.index].slot==kNoId)return {};
        ++uses_[v.index];return addresses_[v.index];
    }
    bool setup() {
        const auto n=b_.instructions.size();
        if(!n||n>pair_work_limit||b_.temps.size()>2*pair_work_limit||b_.temps.size()<b_.parameter_count||
           b_.slots.size()>64||b_.slots.size()<b_.parameter_count||b_.layout.empty()||b_.layout.size()>4096||
           b_.blocks.size()!=b_.layout.size()||b_.pointer_bytes!=8||!b_.code_labels.empty()||
           !b_.argument_facts.empty()||b_.operands.size()>2*pair_work_limit||b_.literals.size()>2*pair_work_limit)
            return fail("byte body outside resource or layout limits");
        if(f_.aggregate&&(b_.layout.size()!=1||n!=32||b_.slots.size()!=7))
            return fail("generated aggregate requires seven spills and six field initializers");
        slots_.resize(b_.slots.size());kinds_.assign(b_.temps.size(),K::unknown);
        loaded_.assign(kinds_.size(),kNoId);addresses_.resize(kinds_.size());uses_.resize(kinds_.size());
        transfers_.resize(n);calls_.assign(n,kNoId);texts_.assign(n,kNoId);
        aliases_.address.resize(n);aliases_.field_access.assign(n,kNoId);aliases_.proved_calls.resize(n);
        aliases_.borrowed_load.resize(n);aliases_.call_reads.resize(n);aliases_.read_owner.assign(n,kNoId);
        for(const auto& call:f_.calls) {
            if(call.instruction>=n||calls_[call.instruction]!=kNoId||
               b_.instructions[call.instruction].op!=Opcode::Call)return fail("missing or duplicate byte call site");
            calls_[call.instruction]=call.target;
        }
        for(const auto& site:f_.literals) {
            if(site.instruction>=n||texts_[site.instruction]!=kNoId||
               b_.instructions[site.instruction].op!=Opcode::Addr)return fail("missing or duplicate byte literal site");
            texts_[site.instruction]=site.target;
            effects_.literal_bytes+=site.bytes.size()+1;
        }
        rank_.assign(b_.blocks.size(),kNoId);incoming_.resize(rank_.size());reached_.resize(rank_.size());
        reached_[0]=true;
        for(unsigned i=0;i<b_.layout.size();++i) {
            const auto block=b_.layout[i];
            if(block>=rank_.size()||rank_[block]!=kNoId)return fail("invalid byte block order");
            rank_[block]=i;
        }
        return true;
    }
    bool storage() {
        for(SlotId n=0;n<slots_.size();++n) {
            const auto t=b_.slots[n].type;
            auto& at=slots_[n];
            if(n<b_.parameter_count) {
                if(t!=byte_type(f_.parameters[n])||b_.temps[n].def!=kNoId||b_.temps[n].type!=t)
                    return fail("byte parameter or spill width differs");
                at.role=Role::input;
                if(f_.parameters[n]==K::receiver)++effects_.outputs;
            } else if(t==pair_bool()||t==pair_word())at.role=Role::scalar;
            else if(t!=byte_type(K::record))return fail("unowned byte slot");
            if(t==byte_type(K::record)||t==b_.pointer_type()) {
                at.region=static_cast<uint32_t>(fields_.size());
                for(unsigned i=0;i<byte_fields;++i)fields_.push_back({n,i,pair_bool(),"byte"});
            }
        }
        return true;
    }
    bool root_address(const Instruction& i) {
        const auto a=i.ops[0];
        if(!placed(i,b_.pointer_type())||i.type!=b_.pointer_type()||i.flags||i.sub||i.immediate||
           !none(i.ops[1])||!none(i.ops[2]))return fail("invalid byte address");
        if(texts_[id_]!=kNoId) {
            if(f_.result!=K::text||a!=Value::symbol(texts_[id_])||i.next>=b_.instructions.size()||
               b_.instructions[i.next].op!=Opcode::Return||b_.instructions[i.next].ops[0]!=Value::temp(i.result))
                return fail("literal is not the direct source return");
            kinds_[i.result]=K::text;++effects_.literals;
        } else {
            if(!slot(a)||b_.slots[a.index].type!=byte_type(K::record))
                return fail("byte address lacks source literal or local record");
            addresses_[i.result]={a.index,byte_fields};
        }
        aliases_.address[id_]=true;return true;
    }
    bool project_field(const Instruction& i) {
        const auto a=address(i.ops[0]);
        if(!a.root()||!placed(i,b_.pointer_type())||!none(i.ops[2])||i.flags||i.immediate||
           i.type!=Type::scalar(TypeKind::I8)||i.index_bounds()!=IndexBounds::InBounds||
           i.sub!=ir_model::IPK_FIELD||!literal(i.ops[1],byte_fields-1))
            return fail("byte projection requires a single inbounds field");
        const auto field=static_cast<unsigned>(b_.literals[i.ops[1].index].low);
        addresses_[i.result]={a.slot,field};aliases_.address[id_]=true;return true;
    }
    bool local(const Instruction& i,SlotId n,bool read) {
        auto& at=slots_[n];
        if(i.type!=b_.slots[n].type||(at.role!=Role::input&&at.role!=Role::scalar))
            return fail("inexact scalar byte access");
        if(read) {
            if(!at.written)return fail("missing preceding byte spill");
            if(i.type==b_.pointer_type())addresses_[i.result]={n,byte_fields};
            else {
                kinds_[i.result]=i.type==pair_word()?K::boolean:K::byte;
                loaded_[i.result]=n;
            }
            return true;
        }
        const auto v=i.ops[0];
        if(at.role==Role::input) {
            if(at.written||v!=Value::temp(n))return fail("rebound byte input");
            ++effects_.inputs;
        } else if(i.type==pair_word()?!(literal(v,1)||(truth(v)&&b_.temps[v.index].type==pair_word())):
                  !scalar(v,K::byte))return fail("invalid scalar byte store");
        at.written=true;return true;
    }
    bool memory(const Instruction& i) {
        const bool read=i.op==Opcode::Load;
        const auto loc=i.ops[read?0:1];
        if((i.flags&~IF_TYPED)||i.sub||i.immediate||!none(i.ops[2])||
           (read?(!placed(i,i.type)||!none(i.ops[1])):i.result!=kNoId))
            return fail("invalid byte load or store");
        if(slot(loc))return local(i,loc.index,read);
        const auto a=address(loc);
        if(a.slot==kNoId||a.field>=byte_fields||i.type!=pair_bool())
            return fail("byte memory lacks an exact field");
        auto& at=slots_[a.slot];
        if(at.region==kNoId||at.region+a.field>=fields_.size())return fail("missing byte storage");
        if(read) {
            if(at.role!=Role::result)return fail("read outside materialized byte result");
            kinds_[i.result]=K::byte;at.read=true;++effects_.field_reads;
        } else {
            const auto v=i.ops[0];
            if(!f_.aggregate||a.slot||a.field!=effects_.field_writes||!temp(v)||loaded_[v.index]!=1+a.field||
               !scalar(v,K::byte))return fail("byte aggregate does not transfer actual members in order");
            ++effects_.field_writes;
        }
        aliases_.field_access[id_]=at.region+a.field;return true;
    }
    bool copy(const Instruction& i) {
        const auto v=i.ops[0];const auto dst=address(i.ops[1]);
        if(!dst.root()||!temp(v)||kinds_[v.index]!=K::record||!none(i.ops[2])||i.result!=kNoId||
           !i.type.is_void()||i.flags||i.sub||i.immediate!=byte_fields)
            return fail("byte copy requires exact six-byte call storage");
        auto& out=slots_[dst.slot];
        const auto from=b_.temps[v.index].def;
        if(from>=b_.instructions.size()||calls_[from]==kNoId||b_.instructions[from].next!=id_||
           out.role!=Role::fresh||++uses_[v.index]!=1)return fail("detached or reused byte call result");
        out.role=Role::result;
        transfers_[id_].members=byte_fields;transfers_[id_].write=out.region;
        ++effects_.copies;return true;
    }
    bool receiver(Value v) {
        const auto a=address(v);
        if(!a.root()||f_.result!=K::record)return fail("byte constructor requires a local result");
        auto& at=slots_[a.slot];
        const auto bit=uint64_t(1)<<a.slot;
        if((at.role!=Role::fresh&&at.role!=Role::aggregate)||(constructed_&bit))
            return fail("byte construction overlaps a live object");
        // A union of possible prior constructions rejects a second write
        // on any path. The separate MAY-uninitialized solver must still
        // prove the complementary all-path read at each record return.
        constructed_|=bit;at.role=Role::aggregate;
        transfers_[id_].members=byte_fields;transfers_[id_].write=at.region;
        ++effects_.aggregate_calls;return true;
    }
    bool call(const Instruction& i) {
        const auto target=calls_[id_];
        if(target==kNoId||i.ops[0]!=Value::symbol(target)||!none(i.ops[1])||!none(i.ops[2])||
           i.sub||(i.flags&~IF_SIGNATURE))return fail("missing direct byte call");
        const auto& dest=table_.functions.at(target);
        if(((i.flags&IF_SIGNATURE)&&i.immediate!=dest.signature)||i.extra_count!=dest.parameters.size()||
           i.type!=byte_type(dest.result)||dest.result==K::text||
           (i.type.is_void()?i.result!=kNoId:!placed(i,i.type)))return fail("byte call signature differs");
        for(unsigned n=0;n<i.extra_count;++n) {
            const auto arg=b_.operands[i.extra_first+n];
            if(dest.parameters[n]==K::receiver) {
                if(!receiver(arg))return false;
            } else if(!scalar(arg,K::byte))return fail("byte call argument mismatch");
            ++effects_.arguments;
        }
        if(dest.result==K::record) {
            if(i.next>=b_.instructions.size()||b_.instructions[i.next].op!=Opcode::CopyObject||
               b_.instructions[i.next].ops[0]!=Value::temp(i.result))
                return fail("byte record lacks immediate materialization");
            ++effects_.record_calls;
        }
        if(!i.type.is_void())kinds_[i.result]=dest.result;
        aliases_.proved_calls[id_]=true;++effects_.calls;return true;
    }
    bool returned(const Instruction& i) {
        const auto a=i.ops[0];
        if(i.type!=byte_type(f_.result))return fail("byte return type differs");
        if(f_.aggregate) {
            if(!none(a)||effects_.field_writes!=byte_fields)return fail("incomplete byte initializer");
            transfers_[id_].members=byte_fields;transfers_[id_].reads.push_back(slots_[0].region);
            ++effects_.output_checks;
        } else if(f_.result==K::record) {
            if(!slot(a)||slots_[a.index].role!=Role::aggregate||slots_[a.index].read)
                return fail("byte record return lacks unique constructed owner");
            transfers_[id_].members=byte_fields;transfers_[id_].reads.push_back(slots_[a.index].region);
            slots_[a.index].read=true;
        } else if(f_.result==K::text) {
            if(!temp(a)||kinds_[a.index]!=K::text||++uses_[a.index]!=1)
                return fail("byte pointer return lacks unique literal");
        } else if(!scalar(a,f_.result))return fail("invalid byte scalar return");
        ++effects_.returns;return true;
    }
    bool numeric(const Instruction& i) {
        const auto a=i.ops[0],b=i.ops[1];
        if(i.flags||!none(i.ops[2])||!placed(i,instruction_result_type(i,b_.pointer_type())))return false;
        if(i.op==Opcode::Compare) {
            const auto k=i.type==pair_bool()?K::byte:K::u32;
            if(i.immediate||i.type!=byte_type(k)||!scalar(a,k)||!scalar(b,k)||
               (i.sub!=uint8_t(ComparePredicate::Eq)&&i.sub!=uint8_t(ComparePredicate::Ne)))return false;
            kinds_[i.result]=K::boolean;return true;
        }
        if(i.op!=Opcode::Convert||!none(b))return false;
        const auto src=convert_source_type(i);
        if(i.type==integral_u32()&&src==pair_bool()&&i.sub==uint8_t(ConvertOp::ZExt)&&scalar(a,K::byte))
            kinds_[i.result]=K::u32;
        else if(i.type==pair_bool()&&src==pair_word()&&i.sub==uint8_t(ConvertOp::Trunc)&&
                truth(a)&&b_.temps[a.index].type==src)kinds_[i.result]=K::boolean;
        else return false;
        return true;
    }
    bool edge(Value v) {
        if(!v.is(ValueKind::Block)||v.index>=rank_.size())return false;
        const auto to=rank_[v.index];
        if(to<=position_)return false;
        incoming_[to]|=constructed_;reached_[to]=true;return true;
    }
    bool term(const Instruction& i) {
        if(i.flags||i.sub||i.result!=kNoId||i.immediate)return false;
        if(i.op==Opcode::Return)return none(i.ops[1])&&none(i.ops[2])&&returned(i);
        if(!i.type.is_void())return false;
        if(i.op==Opcode::Jump)return none(i.ops[1])&&none(i.ops[2])&&edge(i.ops[0]);
        if(i.op==Opcode::Branch) {
            ++effects_.branches;
            return truth(i.ops[0])&&edge(i.ops[1])&&edge(i.ops[2]);
        }
        if(i.op!=Opcode::Switch||!none(i.ops[2])||!i.extra_count||i.extra_count%2||i.extra_count>512||
           !temp(i.ops[0])||!scalar(i.ops[0],K::byte)||!edge(i.ops[1]))return false;
        bool seen[256]={};
        for(unsigned j=0;j<i.extra_count;j+=2) {
            const auto k=b_.operands[i.extra_first+j];
            if(!literal(k,255)||seen[b_.literals[k.index].low]||!edge(b_.operands[i.extra_first+j+1]))
                return false;
            seen[b_.literals[k.index].low]=true;
        }
        ++effects_.switches;effects_.cases+=i.extra_count/2;return true;
    }
    bool inspect(const Instruction& i,bool tail,unsigned ordinal) {
        if(i.op!=Opcode::Index&&i.order!=MemoryOrder::Relaxed)return fail("unsupported byte memory order");
        if(i.extra_count&&((i.op!=Opcode::Call&&i.op!=Opcode::Switch)||
           i.extra_first>b_.operands.size()||i.extra_count>b_.operands.size()-i.extra_first))
            return fail("invalid byte extra operands");
        if(ordinal<b_.parameter_count&&(position_||tail||i.op!=Opcode::Store||
           i.ops[0]!=Value::temp(ordinal)||i.ops[1]!=Value::slot(ordinal)))
            return fail("byte inputs require exact ordered entry spills");
        if(tail)return term(i);
        switch(i.op) {
        case Opcode::Addr:return root_address(i);
        case Opcode::Index:return project_field(i);
        case Opcode::CopyObject:return copy(i);
        case Opcode::Load:case Opcode::Store:return memory(i);
        case Opcode::Call:return call(i);
        case Opcode::Compare:case Opcode::Convert:return numeric(i);
        default:return fail("unsupported byte opcode or early terminator");
        }
    }
    bool close() {
        std::vector<bool> seen(b_.instructions.size(),false);
        unsigned ordinal=0;
        for(;position_<b_.layout.size();++position_) {
            const auto& block=b_.blocks[b_.layout[position_]];
            constructed_=incoming_[position_];
            id_=block.first;
            if(!reached_[position_]) {
                // A switch with a default and no fallthrough may leave a
                // single isolated compiler-generated zero return.
                if(!effects_.switches||position_+1!=b_.layout.size()||id_>=seen.size()||id_!=block.last||
                   b_.instructions[id_].op!=Opcode::Return||!literal(b_.instructions[id_].ops[0],0))
                    return fail("unreachable byte block");
            }
            for(;;) {
                if(id_>=seen.size()||seen[id_])return fail("unowned byte instruction");
                seen[id_]=true;
                const auto& i=b_.instructions[id_];
                if(!inspect(i,id_==block.last,ordinal++))return false;
                if(id_==block.last)break;
                id_=i.next;
            }
        }
        if(ordinal!=seen.size()||!effects_.returns||effects_.inputs!=b_.parameter_count||
           effects_.calls!=f_.calls.size()||effects_.literals!=f_.literals.size())
            return fail("incomplete byte instruction or edge coverage");
        for(const auto& s:slots_)if(s.role==Role::fresh||
           ((s.role==Role::aggregate||s.role==Role::result)&&!s.read))
            return fail("byte record was never materialized or consumed");
        for(unsigned n=b_.parameter_count;n<kinds_.size();++n)
            if((kinds_[n]==K::record||kinds_[n]==K::text||addresses_[n].slot!=kNoId)&&!uses_[n])
                return fail("byte record or address not accounted for");
        return true;
    }
public:
    ByteProjection(const FunctionBody& b,const NativeByteFunction& f,const NativeByteContracts& table)
        :b_(b),f_(f),table_(table){}
    LowirSlotInitPartitions run(NativeByteEffects& totals) {
        if(!setup()||!storage()||!close()) {
            LowirSlotInitPartitions refused;
            refused.unsupported=failure_;refused.unsupported_inst=id_;
            return refused;
        }
        auto projected=lower_slot_init_partitions_impl(b_,&aliases_,fields_,&transfers_);
        if(projected.supported())totals=effects_;
        return projected;
    }
};
} // namespace

LowirSlotInitPartitions lower_native_strict_byte_partitions(
        const lowir::Program& p,lowir::SymbolId symbol,const NativeByteContracts& table,NativeByteEffects& totals) {
    totals={};
    const auto found=table.functions.find(symbol);
    if(found==table.functions.end()||!byte_identities(p,table)) {
        LowirSlotInitPartitions refused;
        refused.unsupported="invalid byte source identity, closure, literal, layout or ABI";
        return refused;
    }
    const auto& b=*p.functions[p.symbols[symbol].detail].body;
    return ByteProjection(b,found->second,table).run(totals);
}
