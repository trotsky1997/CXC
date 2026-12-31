// SPDX-License-Identifier: Apache-2.0
// Joined while both the semantic graph and the ordinary lowering live.
// The statement verifier grants no authority to a symbol by itself.
struct StrictParserSource {
    using Function=sema::FunctionEntity;
    using Lowering=lower::ProgramLowering;
    using Id=lowir::SymbolId;
    using Plan=cxc::gpu_compile::NativeParserContracts;
    const sema::NativeParserSource& src;
    struct Site {
        const Function *owner,*callee;
        uint32_t* destination;
    };
    std::unordered_map<const Function*,unsigned> roles;
    std::unordered_map<const syntax::Expr*,Site> pending;
    explicit StrictParserSource(const sema::NativeParserSource& p):src(p) {}

    bool select(std::unordered_set<const syntax::Expr*>& selected,Plan& t) {
        if(!src.parse||!src.matches||!src.spelling||src.words.size()<2||
           src.words.size()!=src.word_sites.size()||src.words.size()>65||
           src.tests.empty()||src.tests.size()>=UINT8_MAX||!t.tests.empty()||!t.words.empty()||
           !selected.empty())return false;
        const auto site=[&](const syntax::Expr* e,const Function* owner,const Function* callee,uint32_t& into) {
            return e&&owner&&into==lowir::kNoId&&e->facts&&
                e->kind==(callee?syntax::ExprKind::Call:syntax::ExprKind::Literal)&&
                e->facts->entity==callee&&selected.insert(e).second&&
                pending.emplace(e,Site{owner,callee,&into}).second;
        };
        if(!roles.emplace(src.matches,0).second||!roles.emplace(src.parse,1).second||
           !roles.emplace(src.spelling,2).second)return false;
        auto& readers=t.readers;
        readers.size=src.bytes;readers.alignment=src.alignment;
        readers.storage_offset=src.storage_offset;readers.bytes_offset=src.data_offset;
        readers.size_offset=src.size_offset;readers.empty_offset=src.empty_offset;
        for(unsigned i=0;i<4;++i) {
            if(!src.readers[i]||!roles.emplace(src.readers[i],3+i).second)return false;
        }
        if(!site(src.calls[0],src.parse,src.readers[0],t.data_call)||
           !site(src.calls[1],src.parse,src.readers[1],t.size_call))return false;
        for(unsigned i=0;i<2;++i)
            if(!site(src.calls[2+i],src.readers[i],src.readers[i+2],readers.methods[i].call))return false;
        t.vendor_start=src.vendor_start;t.separator=src.separator;t.linux_result=src.linux_result;
        t.words=src.words;
        t.spelling_literals.resize(t.words.size(),lowir::kNoId);
        for(unsigned i=0;i<t.words.size();++i)
            if(!site(src.word_sites[i],src.spelling,nullptr,t.spelling_literals[i]))return false;
        t.tests.resize(src.tests.size());
        for(unsigned i=0;i<src.tests.size();++i) {
            const auto& a=src.tests[i];
            auto& b=t.tests[i];
            b.phase=static_cast<cxc::gpu_compile::NativeParserPhase>(a.phase);
            b.offset=static_cast<cxc::gpu_compile::NativeParserOffset>(a.offset);
            b.key=a.key;b.exact=a.exact;b.group_end=a.group_end;b.ordinal=a.ordinal;
            b.prefix_length=a.prefix_length;b.result=a.result;
            if(!site(a.call,src.parse,src.matches,b.call)||bool(a.spelling)==bool(a.literal))return false;
            if(a.spelling) {
                if(!site(a.spelling,src.parse,src.spelling,b.spelling))return false;
            }else if(!site(a.literal,src.parse,nullptr,b.literal))return false;
        }
        return pending.size()==selected.size();
    }
    bool definition(const Function* f,uint32_t index,Id id,const lowir::Program& p,StrictParser& state) {
        const auto& fn=p.functions[index];
        if(!roles.contains(f)||!fn.body||!f->scope||!f->body||!f->defined||
           !state.by_index.emplace(index,id).second)return false;
        const unsigned role=roles.at(f);
        const auto reg=[&](auto& dst) {
            if(dst.symbol!=lowir::kNoId||dst.source!=UINT32_MAX)return false;
            dst.source=role;dst.symbol=id;dst.signature=fn.signature;
            return true;
        };
        auto& t=state.table;
        if(role==0)return reg(t.matches);
        if(role==1)return reg(t.parse);
        if(role==2)return reg(t.spelling);
        return role<7&&reg(t.readers.methods[role-3]);
    }

    template<class Positions>
    bool finish(const std::unordered_map<const Function*,Id>& emitted,const Lowering& lowering,
                const lowir::Program& p,const Positions& positions,
                std::vector<Lowering::IntegerOperationIdentity>& actual,StrictParser& state) {
        if(emitted.size()!=7||roles.size()!=7||p.functions.size()!=7||state.by_index.size()!=7||
           actual.size()!=pending.size())return false;
        for(const auto& pair:emitted)
            if(lowering.existing_function_symbol(pair.first)!=pair.second||!roles.contains(pair.first))return false;
        std::unordered_set<uint64_t> seen;
        unsigned calls=0,literals=0;
        for(const auto& use:actual) {
            const auto it=pending.find(use.expression);
            if(it==pending.end()||!use.body||use.instruction>=use.body->instructions.size())return false;
            const auto& s=it->second;
            if(!s.destination||*s.destination!=lowir::kNoId||!emitted.contains(s.owner))return false;
            const auto id=emitted.at(s.owner);
            if(id>=p.symbols.size()||p.symbols[id].detail>=p.functions.size()||
               p.functions[p.symbols[id].detail].body.get()!=use.body||
               !seen.insert((uint64_t(id)<<32)|use.instruction).second)return false;
            const auto& ins=use.body->instructions[use.instruction];
            if(!ins.ops[0].is(lowir::ValueKind::Symbol)||ins.ops[0].index>=p.symbols.size())return false;
            const auto target=ins.ops[0].index;
            if(s.callee) {
                if(ins.op!=lowir::Opcode::Call||!emitted.contains(s.callee)||target!=emitted.at(s.callee)||
                   !ins.location||ins.location>use.body->locations.size())return false;
                const auto loc=use.body->location_of(ins);
                const auto point=use.expression->location;
                if(!loc.file||loc.file>=p.names.size()||!loc.line||!loc.column||point==UINT32_MAX||
                   loc.line!=positions.line_of(point)||loc.column!=positions.column_of(point)||
                   positions.file_of(point)!=p.spelling(loc.file))return false;
                *s.destination=use.instruction;
                ++calls;
            }else {
                if(ins.op!=lowir::Opcode::Addr||ins.sub||p.symbols[target].kind!=lowir::SymbolKind::GlobalDefinition)
                    return false;
                *s.destination=target;
                ++literals;
            }
            pending.erase(it);
        }
        if(!pending.empty()||!calls||!literals||calls+literals!=seen.size())return false;
        state.calls=calls;state.literals=literals;
        actual.clear();
        return true;
    }
};

// Bind semantic occurrences while their graph is live. The imported
// declaration acquires its own LowIR signature only in lowering.finish().
template<class Positions>
bool select_parser_forward(const sema::NativeParserForwardSource& src,const StrictParserExport& provider,
    const std::unordered_map<const sema::FunctionEntity*,lowir::SymbolId>& emitted,
    lower::ProgramLowering& lowering,const Positions& positions,
    const std::vector<lower::ProgramLowering::IntegerOperationIdentity>& actual,StrictParser& state) {
    const auto& p=lowering.program();
    if(emitted.size()!=1||!emitted.contains(src.forward)||state.by_index.size()!=1||
       !src.call||!src.call->facts||src.call->facts->entity!=src.target||actual.size()!=1||
       actual[0].expression!=src.call||!actual[0].body||state.interface!=provider.interface||
       !provider.entry.observed())return false;
    const auto caller=lowering.existing_function_symbol(src.forward);
    const auto target=lowering.existing_function_symbol(src.target);
    if(caller!=emitted.at(src.forward)||caller==target||caller>=p.symbols.size()||
       target>=p.symbols.size()||p.symbols[caller].detail>=p.functions.size())return false;
    const auto& fn=p.functions[p.symbols[caller].detail];
    auto& t=state.forward;
    const auto id=actual[0].instruction;
    if(!fn.body||fn.body.get()!=actual[0].body||id>=fn.body->instructions.size())return false;
    const auto& ins=fn.body->instructions[id];
    if(ins.op!=lowir::Opcode::Call||ins.ops[0]!=lowir::Value::symbol(target)||
       !ins.location||ins.location>fn.body->locations.size())return false;
    const auto loc=fn.body->location_of(ins);
    const auto point=src.call->location;
    if(!loc.file||loc.file>=p.names.size()||!loc.line||!loc.column||point==UINT32_MAX||
       loc.line!=positions.line_of(point)||loc.column!=positions.column_of(point)||
       positions.file_of(point)!=p.spelling(loc.file))return false;
    t.caller={0,caller,fn.signature};
    t.target={1,target,lowir::kNoId};
    t.target_object=provider.entry.name();
    t.call=id;t.result_bytes=1;
    t.text_bytes=state.interface.bytes;t.text_alignment=state.interface.alignment;
    return t.text_bytes==40&&t.text_alignment==8&&state.interface.storage_offset==0&&
           state.interface.data_offset==0&&state.interface.size_offset==8&&state.interface.empty_offset==33;
}
