// SPDX-License-Identifier: Apache-2.0
// Included by lowir_slot_init_partitions.cpp. Only the typed, closed
// transfer below can present address and call witnesses to the CFG pass.
namespace {
using namespace lowir;
using StringFamily=NativeStringContracts;

Type string_result(unsigned role) {
    return role==StringFamily::Data||role==StringFamily::StoreData?
        Type::pointer(8):Type::scalar(TypeKind::I64);
}

// The source provider supplies one distinct semantic identity per method.
// Do not infer the method from an ABI spelling, location or graph shape.
bool string_boundaries(const Program& p,const StringFamily& family) {
    if(p.target!=target_model::Target::Linux||p.pointer_type()!=Type::pointer(8)||
       family.size!=40||family.alignment!=8||family.storage_offset!=0||
       family.bytes_offset!=0||family.size_offset!=8||family.empty_offset!=33)return false;
    for(unsigned r=0;r<StringFamily::Count;++r) {
        const auto& method=family.methods[r];
        if(method.source==kNoId||method.symbol>=p.symbols.size()||
           method.signature>=p.signatures.size())return false;
        const auto& sym=p.symbols[method.symbol];
        const auto& m=sym.metadata;
        if(sym.kind!=SymbolKind::FunctionDefinition||sym.detail>=p.functions.size()||
           !m.object||m.object>=p.names.size()||m.binding!=ir_model::SBM_WEAK||
           m.flags!=ir_model::SF_INLINE_HINT||m.visibility!=ir_model::SV_DEFAULT||
           m.role!=ir_model::SR_NONE||m.linkage!=ir_model::LLM_DEFAULT||
           m.storage!=ir_model::GSM_DEFAULT||m.tls_for!=kNoId||m.section||m.no_builtin)return false;
        for(unsigned j=0;j<r;++j) {
            const auto& other=family.methods[j];
            const auto& prior=p.symbols[other.symbol];
            if(method.source==other.source||method.symbol==other.symbol||
               sym.detail==prior.detail||m.object==prior.metadata.object)return false;
        }
        const auto& f=p.functions[sym.detail];
        const auto& s=p.signatures[method.signature];
        const auto& b=s.boundary;
        if(!f.body||f.signature!=method.signature||f.body->parameter_count!=1||
           s.parameter_count!=1||s.first_parameter>=p.parameters.size()||s.result!=string_result(r)||
           b.arity!=ir_model::CAM_FIXED||b.effects!=ir_model::CFXM_DEFAULT||
           b.unwind!=ir_model::CUM_NO||b.returns!=ir_model::CRM_DEFAULT||
           b.noalias_result||b.this_return||b.repeatable||b.result_classes||
           b.result_shape!=ir_model::AggregateShape{}||b.result_shape.reserved)return false;
        const auto& param=p.parameters[s.first_parameter];
        if(param.type!=p.pointer_type()||param.object_bytes!=family.size||
           param.pass!=ir_model::PPM_DIRECT||param.alias!=ir_model::PALM_DEFAULT||
           param.classes||param.shape!=ir_model::AggregateShape{}||param.shape.reserved)return false;
        if(r==StringFamily::Data||r==StringFamily::Size) {
            if(method.call>=f.body->instructions.size())return false;
            const auto& call=f.body->instructions[method.call];
            const auto target=r==StringFamily::Data?StringFamily::StoreData:StringFamily::StoreSize;
            if(call.op!=Opcode::Call||!(call.ops[0]==Value::symbol(family.methods[target].symbol)))return false;
        } else if(method.call!=kNoId)return false;
    }
    return true;
}

// At O0 follow actual successor edges and SSA values, irrespective of block
// numbering, scheduling, or debug names. Every input, output, local slot,
// projection, branch and operand must belong to this dataflow. In particular
// the empty alternative computes an address; it must not read the byte.
class StringReaderProof {
    const Program& program_;
    const FunctionBody& body_;
    const StringFamily& family_;
    const unsigned role_;
    const Type ptr_=Type::pointer(8),none_=Type::scalar(TypeKind::Void);
    ClosedScalarAliases aliases_;
    NativeStringEffects effects_;
    InstId current_=kNoId,next_=kNoId,last_=kNoId;
    bool visited_[16]{},entered_[4]{};
    unsigned steps_=0,definitions_=1,blocks_=0;
    Value self_=Value::none(),joined_=Value::none();

    bool enter(Value label) {
        if(!label.is(ValueKind::Block)||!(label==Value::block(label.index))||
           label.index>=body_.blocks.size()||entered_[label.index])return false;
        entered_[label.index]=true;
        ++blocks_;
        const auto& b=body_.blocks[label.index];
        next_=b.first;
        last_=b.last;
        return true;
    }

    const Instruction* take(Opcode op,Type type,bool defines=false) {
        current_=next_;
        if(current_>=body_.instructions.size()||visited_[current_])return nullptr;
        const auto& i=body_.instructions[current_];
        const bool end=is_terminator(op);
        if(i.op!=op||i.type!=type||i.flags||i.immediate||i.extra_first||
           i.extra_count!=(op==Opcode::Call?1u:0u)||end!=(current_==last_)||
           end!=(i.next==kNoId)||i.location>body_.locations.size())return nullptr;
        if(!i.location&&!body_.locations.empty())return nullptr;
        if(i.location) {
            const auto loc=body_.location_of(i);
            if(!loc.file||loc.file>=program_.names.size()||!loc.line||!loc.column)return nullptr;
        }
        if(op==Opcode::Index) {
            if(i.sub!=ir_model::IPK_FIELD||i.index_bounds()!=IndexBounds::InBounds)return nullptr;
        } else if(i.sub||i.order!=MemoryOrder::Relaxed)return nullptr;
        if(defines) {
            if(!i.result||i.result>=body_.temps.size()||body_.temps[i.result].def!=current_||
               body_.temps[i.result].type!=(op==Opcode::Index?ptr_:type))return nullptr;
            ++definitions_;
        } else if(i.result!=kNoId)return nullptr;
        visited_[current_]=true;
        ++steps_;
        next_=i.next;
        return &i;
    }
    static bool operands(const Instruction& i,Value a,Value b=Value::none()) {
        return i.ops[0]==a&&i.ops[1]==b&&i.ops[2]==Value::none();
    }
    bool slot(Value v) const {
        return v.is(ValueKind::Slot)&&v==Value::slot(v.index)&&v.index<body_.slots.size()&&
               body_.slots[v.index].type==ptr_;
    }
    bool bind() {
        const auto* i=take(Opcode::Store,ptr_);
        if(!i||!slot(i->ops[1])||!operands(*i,Value::temp(0),i->ops[1]))return false;
        self_=i->ops[1];
        ++effects_.inputs;
        return true;
    }
    bool load(Value address,Type type,Value& result) {
        const auto* i=take(Opcode::Load,type,true);
        if(!i||!operands(*i,address))return false;
        if(address.is(ValueKind::Temp)) {
            // The local 'this' pointer must be initialized on this path.
            // The referent itself requires the separate owner proof.
            aliases_.read_owner[current_]=self_.index;
            ++effects_.reads;
        }
        result=Value::temp(i->result);
        return true;
    }
    bool field(uint32_t offset,Value& address) {
        Value root;
        if(!load(self_,ptr_,root))return false;
        const auto* i=take(Opcode::Index,Type::scalar(TypeKind::I8),true);
        if(!i)return false;
        const auto v=i->ops[1];
        if(!v.is(ValueKind::Integer)||v.index>=body_.literals.size()||
           !operands(*i,root,Value::make(ValueKind::Integer,v.index)))return false;
        const auto& bits=body_.literals[v.index];
        if(bits.high||bits.low!=offset)return false;
        aliases_.address[current_]=true;
        address=Value::temp(i->result);
        return true;
    }
    bool forward(Value& result) {
        Value storage;
        if(!field(family_.storage_offset,storage))return false;
        const auto* call=take(Opcode::Call,string_result(role_),true);
        const auto target=role_==StringFamily::Data?StringFamily::StoreData:StringFamily::StoreSize;
        if(!call||current_!=family_.methods[role_].call||
           !operands(*call,Value::symbol(family_.methods[target].symbol))||
           !(body_.operands[0]==storage))return false;
        aliases_.proved_calls[current_]=true;
        aliases_.call_reads[current_].push_back(self_.index);
        ++effects_.calls;
        ++effects_.arguments;
        result=Value::temp(call->result);
        return true;
    }
    bool alternative(Value label,bool nonnull,Value& successor) {
        Value value;
        if(!enter(label)||!field(nonnull?family_.bytes_offset:family_.empty_offset,value))return false;
        if(nonnull&&!load(value,ptr_,value))return false;
        const auto* store=take(Opcode::Store,ptr_);
        if(!store||!slot(store->ops[1])||store->ops[1]==self_||
           !operands(*store,value,store->ops[1]))return false;
        if(nonnull)joined_=store->ops[1];
        else if(!(store->ops[1]==joined_))return false;
        const auto* jump=take(Opcode::Jump,none_);
        if(!jump||!operands(*jump,jump->ops[0]))return false;
        successor=jump->ops[0];
        return true;
    }
    bool data(Value& result) {
        Value bytes,test,on_true,on_false;
        if(!field(family_.bytes_offset,bytes)||!load(bytes,ptr_,test))return false;
        const auto* branch=take(Opcode::Branch,none_);
        if(!branch||!(branch->ops[0]==test))return false;
        ++effects_.branches;
        return alternative(branch->ops[1],true,on_true)&&alternative(branch->ops[2],false,on_false)&&
               on_true==on_false&&enter(on_true)&&load(joined_,ptr_,result);
    }

public:
    StringReaderProof(const Program& p,const FunctionBody& b,const StringFamily& f,unsigned r)
        :program_(p),body_(b),family_(f),role_(r) {}
    LowirSlotInitPartitions run(NativeStringEffects& out) {
        const bool branch=role_==StringFamily::StoreData;
        const bool wrapper=role_==StringFamily::Data||role_==StringFamily::Size;
        const auto n=body_.instructions.size();
        auto fail=[&](const char* why) {
            LowirSlotInitPartitions g;
            g.unsupported=why;
            g.unsupported_inst=current_;
            return g;
        };
        if(!n||n>16||body_.pointer_bytes!=8||body_.temps.empty()||body_.temps.size()>10||
           body_.slots.size()!=(branch?2u:1u)||body_.blocks.size()!=(branch?4u:1u)||
           body_.layout.size()!=body_.blocks.size()||body_.operands.size()!=(wrapper?1u:0u)||
           body_.literals.size()>(branch?3u:1u)||!body_.code_labels.empty()||
           !body_.argument_facts.empty()||body_.temps[0].def!=kNoId||body_.temps[0].type!=ptr_)
            return fail("readonly string body has an unsupported layout or parameter");
        aliases_.address.assign(n,false);
        aliases_.field_access.assign(n,kNoId);
        aliases_.proved_calls.assign(n,false);
        aliases_.borrowed_load.assign(n,false);
        aliases_.call_reads.resize(n);
        aliases_.read_owner.assign(n,kNoId);
        if(!enter(Value::block(body_.layout.front()))||!bind())return fail("invalid immutable string receiver");
        Value address,result;
        if(wrapper) {
            if(!forward(result))return fail("string forwarding edge differs from its checked call");
        } else if(branch) {
            if(!data(result))return fail("string data must select the pointer or its own empty byte address");
        } else if(!field(family_.size_offset,address)||!load(address,string_result(role_),result)) {
            return fail("string size is not a full-width load of the checked member");
        }
        const auto* ret=take(Opcode::Return,string_result(role_));
        if(!ret||!operands(*ret,result)||steps_!=n||definitions_!=body_.temps.size()||
           blocks_!=body_.blocks.size())return fail("incomplete readonly string result or extra operations");
        ++effects_.returns;
        auto graphs=lower_slot_init_partitions_impl(body_,&aliases_);
        if(graphs.supported())out=effects_;
        return graphs;
    }
};
} // namespace

LowirSlotInitPartitions lower_native_strict_string_partitions(
    const lowir::Program& p,lowir::SymbolId symbol,const NativeStringContracts& family,NativeStringEffects& out) {
    out={};
    if(string_boundaries(p,family)) {
        for(unsigned r=0;r<StringFamily::Count;++r)if(family.methods[r].symbol==symbol) {
            const auto& f=p.functions[p.symbols[symbol].detail];
            return StringReaderProof(p,*f.body,family,r).run(out);
        }
    }
    LowirSlotInitPartitions failure;
    failure.unsupported="missing or inconsistent readonly string source/ABI/call identities";
    return failure;
}
