// SPDX-License-Identifier: Apache-2.0
// Included once by the native ABI reader. No source spellings authorize
// an address or a transfer. Only the seven positions below are in scope.
using ParserContracts=cxc::gpu_compile::NativeParserContracts;
using StringRoles=cxc::gpu_compile::NativeStringContracts;
bool parser_member(const ParserContracts& p,uint32_t id) {
    for(const auto& f:p.readers.methods)if(f.symbol==id)return true;
    return p.spelling.symbol==id||p.matches.symbol==id||p.parse.symbol==id;
}

bool parser_unit(const lowir::Program& p,const ParserContracts& c) {
    const auto& r=c.readers;
    if(p.target!=target_model::Target::Linux||p.pointer_type()!=Type::pointer(8)||
       p.functions.size()!=7||p.symbols.size()>1024||p.symbols.size()!=p.globals.size()+7||
       !p.aliases.empty()||!p.function_bindings.empty()||!p.equivalent_entries.empty()||!p.jump_thunks.empty()||
       c.data_call==lowir::kNoId||c.size_call==lowir::kNoId||c.tests.empty()||c.tests.size()>256||
       c.spelling_literals.size()!=c.words.size()||c.words.size()<2||c.words.size()>257||
       c.linux_result>=c.words.size()-1||!c.vendor_start||c.vendor_start>255||c.separator>127||
       r.size!=40||r.alignment!=8||r.storage_offset||r.bytes_offset||r.size_offset!=8||r.empty_offset!=33)
        return false;
    std::unordered_set<uint32_t> sources,functions,names;
    const auto ptr=p.pointer_type(),byte=Type::scalar(TypeKind::U8),word=Type::scalar(TypeKind::I64);
    // Called before each function is released. Its siblings may already
    // have been emitted, but all signature and symbol records remain live.
    const auto role=[&](uint32_t id,uint32_t source,uint32_t signature,bool reader,Type result) {
        if(id>=p.symbols.size()||signature>=p.signatures.size()||
           source==lowir::kNoId||!sources.insert(source).second)return false;
        const bool parse=id==c.parse.symbol,match=id==c.matches.symbol;
        const bool weak=reader||id==c.spelling.symbol;
        const auto& sym=p.symbols[id];
        const auto& m=sym.metadata;
        if(sym.kind!=lowir::SymbolKind::FunctionDefinition||sym.detail>=p.functions.size()||
           p.functions[sym.detail].signature!=signature||!functions.insert(sym.detail).second||
           !m.object||m.object>=p.names.size()||!names.insert(m.object).second||
           m.binding!=(weak?ir_model::SBM_WEAK:match?ir_model::SBM_INTERNAL:ir_model::SBM_STRONG)||
           m.flags!=(weak?unsigned(lowir::SF_INLINE_HINT):0u)||m.visibility||m.section||m.no_builtin||
           m.role!=ir_model::SR_NONE||m.storage!=ir_model::GSM_DEFAULT||
           m.linkage!=ir_model::LLM_DEFAULT||m.tls_for!=lowir::kNoId)return false;
        const auto& s=p.signatures[signature];
        const auto& b=s.boundary;
        const unsigned n=match?5:parse?2:1;
        if(s.result!=result||s.parameter_count!=n||s.first_parameter>p.parameters.size()||
           n>p.parameters.size()-s.first_parameter||b.arity!=ir_model::CAM_FIXED||
           b.effects!=ir_model::CFXM_DEFAULT||b.returns!=ir_model::CRM_DEFAULT||b.repeatable||
           b.unwind!=(reader||match?ir_model::CUM_NO:ir_model::CUM_DEFAULT)||b.noalias_result||
           b.this_return||b.result_classes||b.result_shape!=ir_model::AggregateShape{}||b.result_shape.reserved)
            return false;
        for(unsigned j=0;j<n;++j) {
            const auto& a=p.parameters[s.first_parameter+j];
            const auto type=reader||parse?ptr:!match||j==4?byte:j==0||j==3?ptr:word;
            const auto extent=reader?r.size:parse?(j?1u:r.size):0u;
            if(a.type!=type||a.pass!=(parse?ir_model::PPM_BY_ADDRESS:ir_model::PPM_DIRECT)||
               a.object_bytes!=extent||a.alias!=ir_model::PALM_DEFAULT||a.classes||
               a.shape!=ir_model::AggregateShape{}||a.shape.reserved)return false;
        }
        return true;
    };
    for(unsigned j=0;j<StringRoles::Count;++j) {
        const auto& f=r.methods[j];
        const bool outer=j==StringRoles::Data||j==StringRoles::Size;
        const bool text=j==StringRoles::Data||j==StringRoles::StoreData;
        if((f.call!=lowir::kNoId)!=outer||!role(f.symbol,f.source,f.signature,true,text?ptr:word))return false;
    }
    return role(c.matches.symbol,c.matches.source,c.matches.signature,false,byte)&&
           role(c.parse.symbol,c.parse.source,c.parse.signature,false,byte)&&
           role(c.spelling.symbol,c.spelling.source,c.spelling.signature,false,ptr);
}

class ParserMir {
    using K=lowir::TypeKind;
    using Phase=cxc::gpu_compile::NativeParserPhase;
    using Offset=cxc::gpu_compile::NativeParserOffset;
    const lowir::Program& p_;
    const ParserContracts& c_;
    const Function& m_;
    NativeStrictTransferPlan& transfers_;
    uint32_t at_=0,block_=0;
    std::size_t calls_=0,tests_=0;
    std::unordered_set<uint32_t> observed_;
    static Operand g(Reg reg) {return Operand::make_reg(reg);}
    static Operand num(uint32_t value) {return Operand::make_imm(value);}
    static Operand home(int32_t d) {return Operand::make_frame(d);}
    static Operand sym(uint32_t s) {return Operand::make_symbol(s);}
    static bool same(const Operand& a,const Operand& b) {
        return a.kind==b.kind&&a.reg==b.reg&&a.index==b.index&&a.scale==b.scale&&
               a.type==b.type&&a.access==b.access&&a.disp==b.disp&&a.symbol==b.symbol&&
               a.imm==b.imm&&a.imm_high==b.imm_high;
    }
    bool eat(Op op,K k,const Operand& a,const Operand& b=Operand{},unsigned sub=0,
             unsigned flags=0,unsigned aux=0,unsigned aux2=0) {
        if(block_>=m_.blocks.size()||at_>=m_.insts.size())return false;
        const auto& block=m_.blocks[block_];
        const auto& i=m_.insts[at_++];
        return at_<=block.first+block.count&&i.op==op&&i.type==k&&i.type2==K::Void&&
               i.nops==(b.kind==OperandKind::None?1:2)&&i.sub==sub&&i.flags==flags&&
               i.aux==aux&&i.aux2==aux2&&!i.eh&&same(i.ops[0],a)&&same(i.ops[1],b)&&
               same(i.ops[2],Operand{});
    }
    bool close() {
        if(block_>=m_.blocks.size())return false;
        const auto& b=m_.blocks[block_++];
        return b.first+b.count==at_;
    }
    bool mov(Reg dst,const Operand& src) {return eat(Op::Mov,K::Void,g(dst),src);}
    bool cmp(const Operand& a,const Operand& b,K k=K::I64) {return eat(Op::Cmp,k,a,b);}
    bool load(Reg dst,int32_t slot) {return eat(Op::Load,K::I64,g(dst),home(slot));}
    bool store(int32_t slot,const Operand& value) {return eat(Op::Store,K::I64,home(slot),value);}
    bool ret(K k,Reg value=RAX) {return eat(Op::Ret,k,g(value))&&close();}
    bool done(bool value) {return mov(RAX,num(value))&&ret(K::U8);}
    bool increment(int32_t slot,Reg value) {
        return load(value,slot)&&eat(Op::Add,K::I64,g(value),num(1))&&store(slot,g(value));
    }
    // Every jump must terminate its owning block, every conditional
    // must be followed by the expected complementary transfer.
    bool jump(uint32_t to) {
        return to<m_.blocks.size()&&eat(Op::Jmp,K::Void,Operand::make_label(to))&&close();
    }
    bool next() {return jump(block_+1);}
    bool branch(unsigned cc,uint32_t taken,uint32_t other) {
        return taken<m_.blocks.size()&&
               eat(Op::Jcc,K::Void,Operand::make_label(taken),Operand{},cc)&&jump(other);
    }
    // Tie each finalized MIR call to its *particular* checked LowIR
    // instruction, not just to the multiset of called functions.
    bool call(uint32_t target,uint32_t instruction) {
        if(!parser_member(c_,target)||calls_>=m_.abi_calls.size()||
           calls_>=transfers_.calls.size()||!observed_.insert(instruction).second)return false;
        const auto& selected=m_.abi_calls[calls_];
        auto& site=transfers_.calls[calls_++];
        if(selected.lowir_instruction!=instruction||selected.symbol!=target||
           site.target!=target||site.tail||site.instruction!=at_||
           site.lowir_instruction!=lowir::kNoId||site.object_symbol!=lowir::kNoId)return false;
        const auto& body=*p_.functions[p_.symbols[m_.symbol].detail].body;
        if(instruction>=body.instructions.size())return false;
        const auto& i=body.instructions[instruction];
        const auto id=p_.functions[p_.symbols[target].detail].signature;
        const auto& s=p_.signatures[id];
        if(i.op!=lowir::Opcode::Call||i.sub||i.ops[0]!=lowir::Value::symbol(target)||
           i.type!=s.result||i.extra_count!=s.parameter_count||i.extra_first>body.operands.size()||
           i.extra_count>body.operands.size()-i.extra_first||
           ((i.flags&lowir::IF_SIGNATURE)&&i.immediate!=id))return false;
        const unsigned flags=s.boundary.unwind==ir_model::CUM_NO?unsigned(MF_UNWIND_NO):0;
        if(!eat(Op::Call,K::Void,sym(target),Operand{},0,flags,selected.argument_mask))return false;
        site.lowir_instruction=instruction;
        return true;
    }

    bool reader() {
        const auto& r=c_.readers;
        const auto* f=r.methods;
        const auto id=m_.symbol;
        if(id==f[StringRoles::Data].symbol)
            return call(f[StringRoles::StoreData].symbol,f[StringRoles::Data].call)&&ret(K::Ptr);
        if(id==f[StringRoles::Size].symbol)
            return call(f[StringRoles::StoreSize].symbol,f[StringRoles::Size].call)&&ret(K::I64);
        if(id==f[StringRoles::StoreSize].symbol)
            return eat(Op::Load,K::I64,g(RAX),Operand::make_mem(RDI,int32_t(r.size_offset)))&&ret(K::I64);
        const auto pointer=Operand::make_mem(RDI,int32_t(r.bytes_offset));
        return id==f[StringRoles::StoreData].symbol&&cmp(pointer,num(0),K::Ptr)&&branch(CC_NE,1,2)&&
               eat(Op::Load,K::Ptr,g(R8),pointer)&&eat(Op::Store,K::Ptr,home(-8),g(R8))&&jump(3)&&
               eat(Op::Lea,K::Void,g(R8),Operand::make_mem(RDI,int32_t(r.empty_offset)))&&
               eat(Op::Store,K::Ptr,home(-8),g(R8))&&jump(3)&&
               eat(Op::Load,K::Ptr,g(RAX),home(-8))&&ret(K::Ptr);
    }
    bool spelling() {
        const auto count=uint32_t(c_.words.size()-1);
        if(m_.jump_targets.size()!=count||m_.blocks.size()!=count+3||!next()||
           !cmp(g(RDI),num(count-1))||
           !eat(Op::Jcc,K::Void,Operand::make_label(count+2),Operand{},CC_A)||
           !eat(Op::JumpTable,K::Void,g(RDI),Operand{},0,0,0,count)||!close())return false;
        std::vector<uint32_t> by_block(count,lowir::kNoId);
        for(unsigned i=0;i<count;++i) {
            const auto to=m_.jump_targets[i];
            if(to<2||to>=count+2||by_block[to-2]!=lowir::kNoId||
               c_.spelling_literals[i]>=p_.symbols.size())return false;
            by_block[to-2]=c_.spelling_literals[i];
        }
        for(auto literal:by_block)if(!mov(RAX,sym(literal))||!ret(K::Ptr))return false;
        return mov(RAX,sym(c_.spelling_literals.back()))&&ret(K::Ptr);
    }
    bool matches() {
        // Both false paths dominate a return. The index is compared
        // before any load from RDI and advanced only on byte equality.
        if(!cmp(g(RDX),g(RSI))||!branch(CC_A,1,2)||!done(false)||!next()||
           !store(-8,num(0))||!next())return false;
        const auto loop=block_;
        if(!load(R9,-8)||!eat(Op::Load,K::I8,g(R9),Operand::make_mem(RCX,0,R9))||
           !cmp(g(R9),num(0),K::I32)||!branch(CC_NE,loop+1,loop+6)||
           !load(R9,-8)||!mov(RAX,g(RSI))||!eat(Op::Sub,K::I64,g(RAX),g(RDX))||
           !cmp(g(R9),g(RAX))||!branch(CC_E,loop+3,loop+2))return false;
        if(!mov(R9,g(RDX))||!eat(Op::Add,K::I64,g(R9),home(-8))||
           !eat(Op::Load,K::I8,g(R9),Operand::make_mem(RDI,0,R9))||!load(RAX,-8)||
           !eat(Op::Load,K::I8,g(RAX),Operand::make_mem(RCX,0,RAX))||
           !cmp(g(R9),g(RAX),K::I32)||!branch(CC_NE,loop+3,loop+4)||
           !done(false)||!next()||!increment(-8,R9)||!jump(loop))return false;
        const auto end=block_;
        return cmp(g(R8),num(0),K::U8)&&branch(CC_E,end+2,end+1)&&
               load(R8,-8)&&mov(R9,g(RSI))&&eat(Op::Sub,K::I64,g(R9),g(RDX))&&cmp(g(R8),g(R9))&&
               eat(Op::Setcc,K::Void,g(R8),Operand{},CC_E)&&eat(Op::Movzx,K::Void,g(R8),g(R8))&&
               store(-16,g(R8))&&jump(end+3)&&store(-16,num(1))&&next()&&
               load(R8,-16)&&eat(Op::Zext,K::U8,g(R8))&&ret(K::U8,R8);
    }

    bool more(Phase phase) const {
        return tests_<c_.tests.size()&&c_.tests[tests_].phase==phase;
    }
    bool predicate(Phase phase,Offset offset) {
        if(!more(phase))return false;
        const auto& test=c_.tests[tests_++];
        const bool literal=test.ordinal==lowir::kNoId;
        if(test.offset!=offset||(offset!=Offset::Zero&&!load(RDX,offset==Offset::Prefix?-8:-16)))
            return false;
        if(literal) {
            if(test.literal>=p_.symbols.size()||test.spelling!=lowir::kNoId||!mov(RCX,sym(test.literal)))
                return false;
        } else if(test.literal!=lowir::kNoId||test.ordinal>=c_.words.size()-1||
                  phase!=Phase::Choice||!mov(RDI,num(test.ordinal))||
                  !call(c_.spelling.symbol,test.spelling))return false;
        return mov(RDI,g(R12))&&mov(RSI,g(R13))&&(offset!=Offset::Zero||mov(RDX,num(0)))&&
               (literal||mov(RCX,g(RAX)))&&mov(R8,num(test.exact))&&
               call(c_.matches.symbol,test.call)&&cmp(g(RAX),num(0),K::U8);
    }
    bool output(uint32_t result) {
        return result<c_.words.size()-1&&eat(Op::Store,K::U8,Operand::make_mem(RBX,0),num(result))&&done(true);
    }
    uint32_t group_size(Phase phase) const {
        for(auto end=tests_;end<c_.tests.size()&&c_.tests[end].phase==phase;++end)
            if(c_.tests[end].group_end)return uint32_t(end-tests_+1);
        return 0;
    }
    bool alternatives(Phase phase) {
        const bool choice=phase==Phase::Choice,tail=phase==Phase::VendorTail;
        const auto offset=choice?Offset::Zero:tail?Offset::Vendor:Offset::Prefix;
        const auto n=group_size(phase);
        if(!n)return false;
        const auto result=c_.tests[tests_].result;
        const auto last=block_+n;
        for(unsigned j=0;j<n;++j) {
            if(!predicate(phase,offset)||c_.tests[tests_-1].result!=result)return false;
            if(choice) {
                if(!branch(CC_NE,last,j+1==n?last+1:block_+1))return false;
            } else if(!branch(CC_E,block_+1,last+1))return false;
        }
        if(choice)return output(result)&&next();
        if(!done(false)||!next())return false;
        return tail||output(result);
    }
    bool separator(unsigned cc,uint32_t beyond) {
        return load(R8,-16)&&cmp(g(R8),g(R13))&&branch(CC_B,block_+1,beyond)&&
               load(R8,-16)&&eat(Op::Load,K::I8,g(R8),Operand::make_mem(R12,0,R8))&&
               cmp(g(R8),num(c_.separator),K::I32)&&branch(cc,block_+1,beyond);
    }
    bool vendor() {
        const uint32_t end=uint32_t(m_.blocks.size()-1);
        if(!predicate(Phase::Kernel,Offset::Zero)||!branch(CC_E,block_+1,end-1)||
           !predicate(Phase::VendorPrefix,Offset::Zero)||!branch(CC_E,block_+1,block_+2)||
           !done(false)||!next()||!store(-16,num(c_.vendor_start))||!next())return false;
        const auto loop=block_,divider=loop+9;
        if(!separator(CC_NE,divider)||!predicate(Phase::VendorLoop,Offset::Vendor)||
           !branch(CC_NE,loop+3,loop+7)||!cmp(home(-16),num(c_.vendor_start))||
           !branch(CC_NE,loop+4,loop+5)||!done(false)||!next()||!jump(divider)||!next()||
           !increment(-16,R8)||!jump(loop))return false;
        if(!separator(CC_E,divider+3)||!increment(-16,R8)||!jump(divider+4)||!next()||
           !alternatives(Phase::VendorTail)||!jump(end)||!next())return false;
        return tests_==c_.tests.size()&&output(c_.linux_result);
    }
    bool parse() {
        const auto* f=c_.readers.methods;
        if(!mov(R14,g(RDI))||!mov(RBX,g(RSI))||!mov(RDI,g(R14))||
           !call(f[StringRoles::Data].symbol,c_.data_call)||!mov(R12,g(RAX))||
           !mov(RDI,g(R14))||!call(f[StringRoles::Size].symbol,c_.size_call)||!mov(R13,g(RAX))||
           !store(-8,num(0))||group_size(Phase::Prefix)!=2)return false;
        if(!predicate(Phase::Prefix,Offset::Zero)||!branch(CC_NE,1,2)||
           !store(-8,num(c_.tests[0].prefix_length))||!jump(6)||
           !predicate(Phase::Prefix,Offset::Zero)||!branch(CC_NE,3,4)||
           !store(-8,num(c_.tests[1].prefix_length))||!jump(5)||!next()||!next())return false;
        const auto n=group_size(Phase::Deployment);
        if(!n||!load(R8,-8)||!cmp(g(R8),num(0))||!branch(CC_NE,block_+1,block_+n+4)||
           !alternatives(Phase::Deployment)||!next()||!more(Phase::Choice))return false;
        do {
            if(!alternatives(Phase::Choice))return false;
        } while(more(Phase::Choice));
        return vendor();
    }
    bool frame() const {
        const bool parser=m_.symbol==c_.parse.symbol,matcher=m_.symbol==c_.matches.symbol;
        const bool storage=m_.symbol==c_.readers.methods[StringRoles::StoreData].symbol;
        const unsigned slots=storage?1:parser||matcher?2:0;
        const auto mask=reg_bit(RBX)|reg_bit(R12)|reg_bit(R13)|reg_bit(R14);
        if(m_.preserve_mask!=(parser?mask:0u)||m_.preserve_offset!=(parser?-48:0)||
           m_.stack_size!=(parser?48u:slots?16u:0u)||m_.bindings.size()!=slots)return false;
        for(unsigned i=0;i<slots;++i) {
            const auto& b=m_.bindings[i];
            if(b.kind!=BindingKind::Slot||b.offset!=-8*(int(i)+1)||
               b.type!=(storage?p_.pointer_type():Type::scalar(K::I64)))return false;
        }
        return true;
    }
public:
    ParserMir(const lowir::Program& p,const ParserContracts& c,const Function& m,NativeStrictTransferPlan& plan)
      :p_(p),c_(c),m_(m),transfers_(plan) {}
    bool run() {
        if(m_.blocks.empty()||m_.blocks.size()>1024||m_.insts.empty()||m_.insts.size()>8192||
           m_.abi_calls.size()!=transfers_.calls.size()||m_.abi_calls.size()>514||
           m_.branches_laid_out||m_.omit_frame_pointer||m_.duplicate_epilogues||m_.placement_valid||
           m_.assembly||m_.shrink_wrapped||m_.aligned_base||m_.aligned_disp||m_.aligned_bytes||
           m_.eh_records_pushed||m_.scratch_bytes||m_.scratch_offset||!m_.code_labels.empty()||
           !m_.eh.landings.empty()||!m_.eh.filters.empty()||!m_.eh.map.empty()||
           !m_.eh.types.empty()||!m_.eh.specs.empty()||m_.eh.slot||
           (m_.symbol!=c_.spelling.symbol&&!m_.jump_targets.empty())||!frame())return false;
        uint32_t at=0;
        for(const auto& block:m_.blocks) {
            if(block.first!=at||!block.count||block.count>m_.insts.size()-at||block.landing)return false;
            at+=block.count;
        }
        const auto& body=p_.functions[p_.symbols[m_.symbol].detail].body;
        if(!body||body->instructions.size()>65536||at!=m_.insts.size())return false;
        const bool valid=m_.symbol==c_.parse.symbol?parse():m_.symbol==c_.matches.symbol?matches():
                         m_.symbol==c_.spelling.symbol?spelling():reader();
        if(!valid||at_!=at||block_!=m_.blocks.size()||calls_!=m_.abi_calls.size())return false;
        std::size_t total=0;
        for(const auto& i:body->instructions)if(i.op==lowir::Opcode::Call)++total;
        return calls_==total;
    }
};
