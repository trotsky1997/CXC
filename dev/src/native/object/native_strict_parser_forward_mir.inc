// SPDX-License-Identifier: Apache-2.0
using ForwardAbi=cxc::gpu_compile::NativeParserForwardAbi;
bool forward_unit(const lowir::Program& p,const NativeStrictParserForward& forward) {
    if(!forward.provider||!forward.provider->observed()||forward.bound||
       !forward.lowir||!forward.lowir->observed()||p.target!=target_model::Target::Linux||
       p.pointer_type()!=Type::pointer(8)||p.functions.size()!=2||p.globals.size()>1024||
       p.symbols.size()!=2+p.globals.size()||p.assembly||!p.aliases.empty()||
       !p.equivalent_entries.empty()||!p.jump_thunks.empty()||!p.function_bindings.empty())return false;
    const auto& a=*forward.lowir;
    const auto function=[&](bool imported) {
        const auto id=imported?a.target:a.caller;
        const auto signature=imported?a.target_signature:a.caller_signature;
        const auto name=imported?a.target_object:a.caller_object;
        if(id>=p.symbols.size()||signature>=p.signatures.size()||name>=p.names.size()||
           !p.names.length(name)||p.names.length(name)>4096)return false;
        const auto& symbol=p.symbols[id];
        const auto& m=symbol.metadata;
        if(symbol.detail>=p.functions.size()||m.object!=name||
           symbol.kind!=(imported?lowir::SymbolKind::FunctionDeclaration:lowir::SymbolKind::FunctionDefinition)||
           p.functions[symbol.detail].signature!=signature||(imported&&p.functions[symbol.detail].body)||
           m.binding!=ir_model::SBM_STRONG||m.visibility||m.section||m.flags||m.no_builtin||
           m.role!=ir_model::SR_NONE||m.storage!=ir_model::GSM_DEFAULT||
           m.linkage!=ir_model::LLM_DEFAULT||m.tls_for!=lowir::kNoId)return false;
        const std::string actual(p.spelling(name));
        if(actual.size()!=p.names.length(name)||(actual==forward.provider->name())!=imported)return false;
        const auto& s=p.signatures[signature];
        const auto& b=s.boundary;
        if(s.result!=Type::scalar(TypeKind::U8)||s.parameter_count!=2||
           s.first_parameter>p.parameters.size()||p.parameters.size()-s.first_parameter<2||
           b.arity!=ir_model::CAM_FIXED||b.returns!=ir_model::CRM_DEFAULT||b.unwind!=ir_model::CUM_DEFAULT||
           b.effects!=ir_model::CFXM_DEFAULT||b.noalias_result||b.this_return||b.repeatable||b.result_classes||
           b.result_shape!=ir_model::AggregateShape{}||b.result_shape.reserved)return false;
        for(unsigned i=0;i<2;++i) {
            const auto& x=p.parameters[s.first_parameter+i];
            if(x.type!=p.pointer_type()||x.pass!=ir_model::PPM_BY_ADDRESS||
               x.object_bytes!=(i?a.result_bytes:a.text_bytes)||x.alias!=ir_model::PALM_DEFAULT||
               x.classes||x.shape!=ir_model::AggregateShape{}||x.shape.reserved)return false;
        }
        return true;
    };
    if(!function(false)||!function(true)||p.symbols[a.caller].detail==p.symbols[a.target].detail)return false;
    for(uint32_t i=0;i<p.symbols.size();++i) {
        if(i==a.caller||i==a.target)continue;
        const auto& s=p.symbols[i];
        if(s.kind!=lowir::SymbolKind::GlobalDefinition||s.metadata.object==a.caller_object||
           s.metadata.object==a.target_object||s.metadata.storage!=ir_model::GSM_READONLY)return false;
    }
    return true;
}

// The projection already established the source facts. Check every
// transferred identity again against this still-live selector body.
bool forward_body(const lowir::Program& p,const ForwardAbi& a) {
    using lowir::Opcode;
    using lowir::Value;
    const auto& owner=p.functions[p.symbols[a.caller].detail].body;
    if(!owner)return false;
    const auto& b=*owner;
    if(b.parameter_count!=2||b.blocks.size()!=1||b.layout.size()!=1||b.layout[0]||
       b.slots.size()!=2||b.instructions.size()!=6||b.operands.size()!=2||b.temps.size()!=5)return false;
    auto next=b.blocks[0].first;
    for(unsigned i=0;i<2;++i) {
        if(next>=6)return false;
        const auto& store=b.instructions[next];
        if(store.op!=Opcode::Store||store.type!=p.pointer_type()||store.flags||store.sub||
           store.ops[0]!=Value::temp(i)||store.ops[1]!=Value::slot(a.slots[i])||
           b.slots[a.slots[i]].type!=p.pointer_type()||b.temps[i].type!=p.pointer_type())return false;
        next=store.next;
    }
    for(unsigned i=0;i<2;++i) {
        if(next>=6)return false;
        const auto& load=b.instructions[next];
        if(load.op!=Opcode::Load||load.type!=p.pointer_type()||load.flags||load.sub||
           load.ops[0]!=Value::slot(a.slots[i])||load.result!=a.arguments[i]||
           b.temps[a.arguments[i]].def!=next||b.operands[i]!=Value::temp(a.arguments[i]))return false;
        next=load.next;
    }
    const auto& call=b.instructions[a.call];
    const auto& ret=b.instructions[a.result];
    return next==a.call&&call.op==Opcode::Call&&call.type==Type::scalar(TypeKind::U8)&&
           !call.flags&&!call.sub&&!call.extra_first&&call.extra_count==2&&call.result==a.returned&&
           b.temps[a.returned].def==a.call&&call.ops[0]==Value::symbol(a.target)&&
           call.next==a.result&&ret.op==Opcode::Return&&ret.type==call.type&&!ret.flags&&!ret.sub&&
           ret.next==lowir::kNoId&&ret.ops[0]==Value::temp(a.returned)&&b.blocks[0].last==a.result;
}

bool forward_mir(const lowir::Program& p,const ForwardAbi& a,const Function& m,NativeStrictTransferPlan& t) {
    if(!forward_body(p,a)||m.abi_calls.size()!=1||t.calls.size()!=1||!t.pairs.empty()||t.frame_bytes||
       t.arithmetic||m.symbol!=a.caller||m.abi_calls[0].symbol!=a.target||
       m.abi_calls[0].lowir_instruction!=a.call||m.blocks.size()!=1||m.blocks[0].first||
       m.blocks[0].count!=2||m.blocks[0].landing||m.insts.size()!=2||!m.jump_targets.empty()||
       m.stack_size||m.scratch_bytes||m.scratch_offset||!m.bindings.empty()||!m.code_labels.empty()||
       m.aligned_base||m.aligned_disp||m.aligned_bytes||m.assembly||m.omit_frame_pointer||m.shrink_wrapped||
       m.branches_laid_out||m.duplicate_epilogues||m.preserve_mask||m.eh_records_pushed||
       !m.eh.landings.empty()||!m.eh.filters.empty()||!m.eh.map.empty()||
       !m.eh.types.empty()||!m.eh.specs.empty()||m.eh.slot)return false;
    // No argument moves, stack arguments or result transformation.
    // A real call returns in RAX. The upper bits remain unspecified.
    auto& site=t.calls.front();
    const auto& call=m.insts[0];
    const auto& ret=m.insts[1];
    if(site.target!=a.target||site.tail||site.instruction||site.lowir_instruction!=lowir::kNoId||
       site.object_symbol!=lowir::kNoId||call.op!=Op::Call||call.type!=TypeKind::Void||
       call.type2!=TypeKind::Void||call.nops!=1||call.flags||call.sub||call.aux2||call.eh||
       call.aux!=(reg_bit(RDI)|reg_bit(RSI))||call.ops[0]!=Operand::make_symbol(a.target)||
       call.ops[0].access!=SymbolAccess::Direct||ret.op!=Op::Ret||ret.type!=TypeKind::U8||
       ret.type2!=TypeKind::Void||ret.nops!=1||ret.flags||ret.sub||ret.aux||ret.aux2||ret.eh||
       ret.ops[0]!=Operand::make_reg(RAX))return false;
    site.lowir_instruction=a.call;
    return true;
}
