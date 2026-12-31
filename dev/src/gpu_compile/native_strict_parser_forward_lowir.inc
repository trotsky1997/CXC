// SPDX-License-Identifier: Apache-2.0
// Included once with the CPU partitioner. Keep the imported translation
// unit's ids out of this proof: only its independently bound ABI name and
// typed reference contract are meaningful across Programs.
namespace {
using namespace lowir;

bool forward_object_name(const Program& p,NameId name,const std::string& expected) {
    if(!name||name>=p.names.size()||expected.empty()||expected.size()>4096||
       p.names.length(name)!=expected.size())return false;
    const auto* actual=p.spelling(name);
    for(unsigned i=0;i<expected.size();++i)if(!actual[i]||actual[i]!=expected[i])return false;
    return true;
}

bool forward_import(const Program& p,const NativeParserForwardContracts& plan) {
    const auto& t=plan.target;
    if(t.symbol>=p.symbols.size()||t.source==kNoId||t.source==plan.caller.source||
       t.signature>=p.signatures.size())return false;
    const auto& s=p.symbols[t.symbol];
    const auto& m=s.metadata;
    if(s.kind!=SymbolKind::FunctionDeclaration||s.detail>=p.functions.size()||
       s.detail==p.symbols[plan.caller.symbol].detail||
       m.binding!=ir_model::SBM_STRONG||m.flags||m.role!=ir_model::SR_NONE||
       m.visibility!=ir_model::SV_DEFAULT||m.linkage!=ir_model::LLM_DEFAULT||
       m.storage!=ir_model::GSM_DEFAULT||m.section||m.tls_for!=kNoId||m.no_builtin||
       !forward_object_name(p,m.object,plan.target_object))return false;
    const auto& f=p.functions[s.detail];
    if(f.body||f.signature!=t.signature||!p.same_entry_abi(plan.caller.symbol,t.symbol))return false;
    // same_entry_abi compares the physical parameter and result shape,
    // not the referent extents, aliasing, throw or call-effect contracts.
    const auto& sig=p.signatures[t.signature];
    const auto& b=sig.boundary;
    if(b.unwind!=ir_model::CUM_DEFAULT||b.effects!=ir_model::CFXM_DEFAULT||
       b.returns!=ir_model::CRM_DEFAULT||b.noalias_result||b.this_return||
       b.repeatable||b.result_shape.reserved||sig.parameter_count!=2)return false;
    for(unsigned i=0;i<2;++i) {
        const auto& arg=p.parameters[sig.first_parameter+i];
        if(arg.object_bytes!=(i?plan.result_bytes:plan.text_bytes)||
           arg.alias!=ir_model::PALM_DEFAULT||arg.shape.reserved)return false;
    }
    return true;
}

bool forward_universe(const Program& p,SymbolId id,const NativeParserForwardContracts& t) {
    if(id!=t.caller.symbol||p.target!=target_model::Target::Linux||p.pointer_type()!=Type::pointer(8)||
       t.text_bytes!=40||t.text_alignment!=8||t.result_bytes!=1||p.functions.size()!=2||
       p.globals.size()>1024||p.symbols.size()!=p.functions.size()+p.globals.size()||
       p.order.size()!=p.symbols.size()||p.assembly||!p.aliases.empty()||
       !p.function_bindings.empty()||!p.equivalent_entries.empty()||!p.jump_thunks.empty()||
       !parser_boundary(p,t.caller,ParserRole::Parse)||
       !forward_object_name(p,p.symbols[id].metadata.object,t.caller_object)||
       !forward_import(p,t))return false;
    std::unordered_set<uint32_t> order,objects,globals;
    for(const auto sym:p.order) {
        if(sym>=p.symbols.size()||!order.insert(sym).second)return false;
        const auto& s=p.symbols[sym];
        const auto& m=s.metadata;
        if(!m.object||m.object>=p.names.size()||!objects.insert(m.object).second)return false;
        if(sym==id||sym==t.target.symbol)continue;
        // No other imports or runtime owners. The driver's independent
        // constant and ELF checks must still account for all named data.
        if(s.kind!=SymbolKind::GlobalDefinition||s.detail>=p.globals.size()||
           !globals.insert(s.detail).second||m.role!=ir_model::SR_NONE||
           m.linkage!=ir_model::LLM_DEFAULT||m.storage!=ir_model::GSM_READONLY||
           m.visibility!=ir_model::SV_DEFAULT||m.flags||m.section||m.no_builtin||m.tls_for!=kNoId||
           (m.binding!=ir_model::SBM_INTERNAL&&m.binding!=ir_model::SBM_WEAK))return false;
        const auto& g=p.globals[s.detail];
        if(g.init==GlobalInit::Constant) {
            if(!g.typed||!g.type.is_integer()||g.constant.kind!=ValueKind::Integer)return false;
        } else if(g.init==GlobalInit::Data) {
            if(g.item_count!=1||g.first_item>=p.data_items.size())return false;
            const auto& item=p.data_items[g.first_item];
            if(item.kind!=DataItemKind::Scalar||!item.type.is_integer()||
               item.constant.kind!=ValueKind::Integer)return false;
        } else return false;
    }
    return globals.size()==p.globals.size();
}

bool forward_body(const Program& p,const FunctionBody& body,const NativeParserForwardContracts& t,
                  NativeParserForwardAbi& abi,InstId& site) {
    const auto ptr=p.pointer_type(),byte=Type::scalar(TypeKind::U8);
    if(body.pointer_bytes!=8||body.parameter_count!=2||body.slots.size()!=2||
       body.blocks.size()!=1||body.layout.size()!=1||body.layout[0]!=0||
       body.instructions.size()!=6||body.operands.size()!=2||body.temps.size()!=5||
       !body.literals.empty()||!body.code_labels.empty()||!body.argument_facts.empty())return false;
    for(unsigned i=0;i<2;++i)
        if(body.temps[i].type!=ptr||body.temps[i].def!=kNoId||body.slots[i].type!=ptr)return false;
    InstId next=body.blocks[0].first;
    bool seen[6]{};
    for(unsigned pos=0;pos<6;++pos) {
        site=next;
        if(site>=6||seen[site])return false;
        seen[site]=true;
        const auto& i=body.instructions[site];
        const bool produces=pos>=2&&pos<=4;
        if(i.op!=(pos<2?Opcode::Store:pos<4?Opcode::Load:pos==4?Opcode::Call:Opcode::Return)||
           i.type!=(pos<4?ptr:byte)||i.flags||i.sub||i.order!=MemoryOrder::Relaxed||
           i.immediate||i.extra_first||i.extra_count!=(pos==4?2u:0u)||!(i.ops[2]==Value::none())||
           (pos>=2&&!(i.ops[1]==Value::none()))||((site==body.blocks[0].last)!=(pos==5))||
           ((i.next==kNoId)!=(pos==5))||i.location>body.locations.size()||
           (!i.location&&!body.locations.empty()))return false;
        if(i.location) {
            const auto loc=body.location_of(i);
            if(!loc.file||loc.file>=p.names.size()||!loc.line||!loc.column)return false;
        }
        if(produces) {
            if(i.result<2||i.result>=5||body.temps[i.result].def!=site||
               body.temps[i.result].type!=i.type)return false;
        } else if(i.result!=kNoId)return false;

        if(pos<2) {
            const auto slot=i.ops[1].index;
            if(!(i.ops[0]==Value::temp(pos))||slot>=2||!(i.ops[1]==Value::slot(slot))||
               (pos==1&&slot==abi.slots[0]))return false;
            abi.slots[pos]=slot;
        } else if(pos<4) {
            if(!(i.ops[0]==Value::slot(abi.slots[pos-2])))return false;
            abi.arguments[pos-2]=i.result;
        } else if(pos==4) {
            if(t.call!=site||!(i.ops[0]==Value::symbol(t.target.symbol))||
               p.call_boundary(i)!=&p.signatures[t.target.signature]||
               !(body.operands[0]==Value::temp(abi.arguments[0]))||
               !(body.operands[1]==Value::temp(abi.arguments[1])))return false;
            abi.call=site;
            abi.returned=i.result;
        } else {
            if(!(i.ops[0]==Value::temp(abi.returned)))return false;
            abi.result=site;
        }
        next=i.next;
    }
    return true;
}
} // namespace

LowirSlotInitPartitions lower_native_strict_parser_forward_partitions(
    const lowir::Program& p,lowir::SymbolId id,const NativeParserForwardContracts& t,
    NativeParserForwardEffects& out) {
    out={};
    lowir::InstId site=lowir::kNoId;
    const auto fail=[&](const char* reason) {
        LowirSlotInitPartitions refused;
        refused.unsupported=reason;
        refused.unsupported_inst=site;
        return refused;
    };
    if(!forward_universe(p,id,t))return fail("forwarder definition, sole import or reference ABI differs");
    const auto& caller=p.symbols[id];
    const auto& body=*p.functions[caller.detail].body;
    NativeParserForwardAbi abi;
    abi.caller=id;abi.target=t.target.symbol;
    abi.caller_signature=t.caller.signature;abi.target_signature=t.target.signature;
    abi.caller_object=caller.metadata.object;abi.target_object=p.symbols[abi.target].metadata.object;
    abi.text_bytes=t.text_bytes;abi.result_bytes=t.result_bytes;
    if(!forward_body(p,body,t,abi,site)||!abi.observed())
        return fail("forwarder must pass both original references in order and return the unmodified bool");

    ClosedScalarAliases aliases;
    const auto n=body.instructions.size();
    aliases.address.assign(n,false);
    aliases.field_access.assign(n,lowir::kNoId);
    aliases.proved_calls.assign(n,false);
    aliases.borrowed_load.assign(n,false);
    aliases.call_reads.resize(n);
    aliases.read_owner.assign(n,lowir::kNoId);
    aliases.proved_calls[abi.call]=true;
    for(auto slot:abi.slots)aliases.call_reads[abi.call].push_back(slot);
    auto graphs=lower_slot_init_partitions_impl(body,&aliases);
    if(graphs.supported()) {
        out.inputs=2;out.calls=1;out.arguments=2;out.returns=1;
        out.abi=abi;
    }
    return graphs;
}
