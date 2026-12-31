// SPDX-License-Identifier: Apache-2.0
// Private inclusion in the partitioning TU. The source plan provides
// identities and decoded values. Neither source spellings nor printed
// LowIR names authorize addresses, reads, writes or calls here.
namespace {
using namespace lowir;

enum class ParserRole { Spelling, Matches, Parse };

bool parser_boundary(const Program& p,const NativeParserFunction& f,ParserRole role) {
    if(f.source==kNoId||f.symbol>=p.symbols.size()||f.signature>=p.signatures.size())return false;
    const bool spell=role==ParserRole::Spelling,parse=role==ParserRole::Parse;
    const auto& symbol=p.symbols[f.symbol];
    const auto& m=symbol.metadata;
    if(symbol.kind!=SymbolKind::FunctionDefinition||symbol.detail>=p.functions.size()||
       m.role!=ir_model::SR_NONE||m.linkage!=ir_model::LLM_DEFAULT||
       m.visibility!=ir_model::SV_DEFAULT||m.storage!=ir_model::GSM_DEFAULT||
       m.tls_for!=kNoId||m.section||m.no_builtin||!m.object||m.object>=p.names.size()||
       m.flags!=(spell?ir_model::SF_INLINE_HINT:0)||
       m.binding!=(spell?ir_model::SBM_WEAK:parse?ir_model::SBM_STRONG:ir_model::SBM_INTERNAL))
        return false;
    const auto& fn=p.functions[symbol.detail];
    const auto& s=p.signatures[f.signature];
    const auto& b=s.boundary;
    const auto ptr=p.pointer_type(),byte=Type::scalar(TypeKind::U8),word=Type::scalar(TypeKind::I64);
    const unsigned count=spell?1:parse?2:5;
    if(fn.signature!=f.signature||!fn.body||fn.body->parameter_count!=count||
       s.parameter_count!=count||s.first_parameter>p.parameters.size()||
       count>p.parameters.size()-s.first_parameter||s.result!=(spell?ptr:byte)||
       b.arity!=ir_model::CAM_FIXED||b.effects!=ir_model::CFXM_DEFAULT||
       b.unwind!=(role==ParserRole::Matches?ir_model::CUM_NO:ir_model::CUM_DEFAULT)||
       b.returns!=ir_model::CRM_DEFAULT||b.noalias_result||b.this_return||b.repeatable||
       b.result_classes||b.result_shape!=ir_model::AggregateShape{}||b.result_shape.reserved)return false;
    for(unsigned i=0;i<count;++i) {
        const auto& arg=p.parameters[s.first_parameter+i];
        const auto type=spell?byte:parse?ptr:i==4?byte:(i==0||i==3)?ptr:word;
        if(arg.pass!=(parse?ir_model::PPM_BY_ADDRESS:ir_model::PPM_DIRECT)||
           arg.type!=type||arg.alias!=ir_model::PALM_DEFAULT||arg.classes||
           arg.object_bytes!=(parse?(i?1u:40u):0u)||
           arg.shape!=ir_model::AggregateShape{}||arg.shape.reserved)return false;
    }
    return true;
}

// The finite key proof is what bounds the matcher loop independently
// of the size of the borrowed payload. The final default may be empty.
bool parser_literal(const Program& p,SymbolId id,const std::string& text) {
    if(id>=p.symbols.size()||text.size()>255)return false;
    const auto& s=p.symbols[id];
    if(s.kind!=SymbolKind::GlobalDefinition||s.detail>=p.globals.size()||s.metadata.object)return false;
    const auto& g=p.globals[s.detail];
    if(g.typed||g.init!=GlobalInit::Data||g.first_item>p.data_items.size()||
       g.item_count!=text.size()+1||g.item_count>p.data_items.size()-g.first_item)return false;
    for(unsigned i=0;i<g.item_count;++i) {
        const auto& d=p.data_items[g.first_item+i];
        const auto byte=i==text.size()?0u:static_cast<unsigned char>(text[i]);
        if((!byte&&i<text.size())||byte>127||d.kind!=DataItemKind::Scalar||
           d.type!=Type::scalar(TypeKind::I8)||d.constant.kind!=ValueKind::Integer||
           d.constant.float_kind!=TypeKind::Void||d.constant.bits.high||d.constant.bits.low!=byte||
           d.amount)return false; // address is inactive on a Scalar item
    }
    return true;
}

bool parser_identities(const Program& p,const NativeParserContracts& t) {
    if(p.symbols.size()>1024||p.functions.size()!=7||p.globals.size()>1024||
       p.symbols.size()!=p.globals.size()+p.functions.size()||
       !p.aliases.empty()||!p.function_bindings.empty()||!p.equivalent_entries.empty()||
       !p.jump_thunks.empty()||!string_boundaries(p,t.readers)||
       !parser_boundary(p,t.parse,ParserRole::Parse)||!parser_boundary(p,t.matches,ParserRole::Matches)||
       !parser_boundary(p,t.spelling,ParserRole::Spelling)||t.words.size()<2||t.words.size()>257||
       t.words.size()!=t.spelling_literals.size()||t.tests.empty()||t.tests.size()>256||
       t.linux_result>=t.words.size()-1||!t.vendor_start||t.vendor_start>255||t.separator>127)return false;
    std::unordered_set<uint32_t> sources,details,names,literals,globals;
    const auto record=[&](uint32_t source,SymbolId sym) {
        const auto& s=p.symbols[sym];
        return sources.insert(source).second&&details.insert(s.detail).second&&names.insert(s.metadata.object).second;
    };
    if(!record(t.parse.source,t.parse.symbol)||!record(t.matches.source,t.matches.symbol)||
       !record(t.spelling.source,t.spelling.symbol))return false;
    for(const auto& f:t.readers.methods)if(!record(f.source,f.symbol))return false;
    for(unsigned i=0;i<t.words.size();++i) {
        if((i+1<t.words.size()&&t.words[i].empty())||
           !parser_literal(p,t.spelling_literals[i],t.words[i]))return false;
        literals.insert(t.spelling_literals[i]);
    }
    for(const auto& test:t.tests) {
        if(test.ordinal==kNoId) {
            if(test.spelling!=kNoId||test.key.empty()||!parser_literal(p,test.literal,test.key))return false;
            literals.insert(test.literal);
        } else if(test.ordinal>=t.words.size()-1||test.literal!=kNoId||!test.key.empty()||
                  test.phase!=NativeParserPhase::Choice||test.spelling==kNoId)return false;
    }
    // Only the witnessed private keys can be addressed; named immutable
    // data also need independent source and physical checks in the driver.
    for(SymbolId id=0;id<p.symbols.size();++id) {
        const auto& s=p.symbols[id];
        const auto& m=s.metadata;
        if(s.kind==SymbolKind::FunctionDefinition)continue;
        if(s.kind!=SymbolKind::GlobalDefinition||s.detail>=p.globals.size()||
           !globals.insert(s.detail).second||m.role!=ir_model::SR_NONE||
           m.linkage!=ir_model::LLM_DEFAULT||m.visibility!=ir_model::SV_DEFAULT||
           m.storage!=ir_model::GSM_READONLY||m.section||m.flags||m.tls_for!=kNoId||m.no_builtin)return false;
        if(literals.contains(id)) {
            if(m.binding!=ir_model::SBM_INTERNAL)return false;
        } else if(!m.object||m.object>=p.names.size()||
                  (m.binding!=ir_model::SBM_INTERNAL&&m.binding!=ir_model::SBM_WEAK))return false;
    }
    return globals.size()==p.globals.size();
}

class ParserProjection {
    using Phase=NativeParserPhase;
    using Offset=NativeParserOffset;
    using Access=NativeParserAccess;
    using Pred=ComparePredicate;
    using Bin=BinaryOp;
    enum Home : unsigned {Bytes,Size,Start,Key,Exact,Cursor,Joined,Text,Output,Prefix,Count};
    const Program& p_;
    const FunctionBody& b_;
    const NativeParserContracts& plan_;
    const ParserRole role_;
    const Type ptr_=Type::pointer(8),byte_=Type::scalar(TypeKind::U8),ch_=Type::scalar(TypeKind::I8),
               word_=Type::scalar(TypeKind::I64),i32_=Type::scalar(TypeKind::I32),none_=Type::scalar(TypeKind::Void);
    ClosedScalarAliases aliases_;
    NativeParserEffects effects_;
    Value homes_[Count]{};
    std::vector<bool> visited_,entered_,operands_;
    InstId next_=kNoId,last_=kNoId,id_=kNoId;
    unsigned steps_=0,blocks_=0,definitions_=0,extras_=0,slots_=0,test_=0;

    bool enter(Value v) {
        if(!v.is(ValueKind::Block)||!(v==Value::block(v.index))||
           v.index>=b_.blocks.size()||entered_[v.index])return false;
        const auto& block=b_.blocks[v.index];
        next_=block.first;
        last_=block.last;
        entered_[v.index]=true;
        ++blocks_;
        return true;
    }
    const Instruction* take(Opcode op,Type type,unsigned sub=0,unsigned count=0) {
        id_=next_;
        if(id_>=b_.instructions.size()||visited_[id_])return nullptr;
        const auto& i=b_.instructions[id_];
        const bool term=is_terminator(op);
        if(i.op!=op||i.type!=type||i.sub!=sub||i.flags||i.extra_count!=count||
           i.extra_first>b_.operands.size()||count>b_.operands.size()-i.extra_first||
           (!count&&i.extra_first)||term!=(id_==last_)||term!=(i.next==kNoId)||
           (op!=Opcode::Convert&&i.immediate)||i.location>b_.locations.size()||
           (!i.location&&!b_.locations.empty()))return nullptr;
        if(i.location) {
            const auto loc=b_.location_of(i);
            if(!loc.file||loc.file>=p_.names.size()||!loc.line||!loc.column)return nullptr;
        }
        if(op==Opcode::Index) {
            if(i.index_bounds()!=IndexBounds::InBounds)return nullptr;
        } else if(i.order!=MemoryOrder::Relaxed)return nullptr;
        if(term||op==Opcode::Store) {
            if(i.result!=kNoId)return nullptr;
        } else {
            if(i.result<b_.parameter_count||i.result>=b_.temps.size()||b_.temps[i.result].def!=id_||
               b_.temps[i.result].type!=instruction_result_type(i,ptr_))return nullptr;
            ++definitions_;
        }
        for(unsigned j=0;j<count;++j) {
            const auto k=i.extra_first+j;
            if(operands_[k])return nullptr;
            operands_[k]=true;
        }
        extras_+=count;
        visited_[id_]=true;
        next_=i.next;
        ++steps_;
        if(op==Opcode::Convert||op==Opcode::Binary||op==Opcode::Compare||
           op==Opcode::Index||op==Opcode::Const) {
            ++effects_.operations;
            effects_.evidence.push_back({id_,Access::Computation,i.result});
        }
        return &i;
    }
    static bool operands(const Instruction& i,Value a,Value b=Value::none()) {
        return i.ops[0]==a&&i.ops[1]==b&&i.ops[2]==Value::none();
    }
    bool number(Value v,uint64_t value) const {
        return v.is(ValueKind::Integer)&&v.float_kind==TypeKind::Void&&v.index<b_.literals.size()&&
            !b_.literals[v.index].high&&b_.literals[v.index].low==value;
    }
    bool store(Home h,Type type,Value value,uint32_t literal=kNoId) {
        const auto* i=take(Opcode::Store,type);
        if(!i||!operands(*i,i->ops[0],i->ops[1])||
           (literal==kNoId?!(i->ops[0]==value):!number(i->ops[0],literal)))return false;
        const auto home=i->ops[1];
        if(!home.is(ValueKind::Slot)||!(home==Value::slot(home.index))||
           home.index>=b_.slots.size()||b_.slots[home.index].type!=type)return false;
        if(homes_[h].is(ValueKind::None)) {
            for(auto used:homes_)if(used==home)return false;
            homes_[h]=home;
            ++slots_;
        }
        return homes_[h]==home;
    }
    bool parameter(Home h,Type type) {
        const unsigned n=effects_.inputs;
        if(n>=b_.parameter_count||b_.temps[n].type!=type||b_.temps[n].def!=kNoId||
           !store(h,type,Value::temp(n)))return false;
        ++effects_.inputs;
        return true;
    }
    bool load(Home h,Value& value) {
        const auto home=homes_[h];
        if(!home.is(ValueKind::Slot))return false;
        const auto* i=take(Opcode::Load,b_.slots[home.index].type);
        if(!i||!operands(*i,home))return false;
        value=Value::temp(i->result);
        return true;
    }
    bool binary(Bin sub,Value a,Value b,Value& out) {
        const auto* i=take(Opcode::Binary,word_,unsigned(sub));
        if(!i||!operands(*i,a,i->ops[1])||
           (b.is(ValueKind::None)?!number(i->ops[1],1):!(b==i->ops[1])))return false;
        out=Value::temp(i->result);
        return true;
    }
    bool cmp(Pred sub,Type type,Value a,Value b,Value& out,uint32_t literal=0) {
        const auto* i=take(Opcode::Compare,type,unsigned(sub));
        if(!i||!operands(*i,a,i->ops[1])||
           (b.is(ValueKind::None)?!number(i->ops[1],literal):!(b==i->ops[1])))return false;
        out=Value::temp(i->result);
        return true;
    }
    bool convert(ConvertOp op,Type type,Type from,Value in,Value& out) {
        const auto* i=take(Opcode::Convert,type,unsigned(op));
        if(!i||convert_source_type(*i)!=from||!operands(*i,i->ops[0])||
           (in.is(ValueKind::None)?!number(i->ops[0],0):!(in==i->ops[0])))return false;
        out=Value::temp(i->result);
        return true;
    }
    bool zero(Value& out) {
        return convert(ConvertOp::SExt,word_,i32_,Value::none(),out);
    }
    bool branch(Value cond,Value& yes,Value& no) {
        const auto* i=take(Opcode::Branch,none_);
        if(!i||!(i->ops[0]==cond)||i->ops[1]==i->ops[2])return false;
        yes=i->ops[1];no=i->ops[2];
        ++effects_.branches;
        return true;
    }
    bool jump(Value& target) {
        const auto* i=take(Opcode::Jump,none_);
        if(!i||!operands(*i,i->ops[0]))return false;
        target=i->ops[0];
        return true;
    }
    bool advance() {
        Value label;
        return jump(label)&&enter(label);
    }
    bool ret(Type type,Value value,uint32_t literal=kNoId) {
        const auto* i=take(Opcode::Return,type);
        ++effects_.returns;
        return i&&operands(*i,i->ops[0])&&
            (literal==kNoId?i->ops[0]==value:number(i->ops[0],literal));
    }
    bool failure() {return ret(byte_,Value::none(),0);}
    bool address(SymbolId literal,Value& out) {
        const auto* i=take(Opcode::Addr,ptr_);
        if(!i||!operands(*i,Value::symbol(literal)))return false;
        aliases_.address[id_]=true;
        ++effects_.literals;
        effects_.evidence.push_back({id_,Access::Literal,literal});
        out=Value::temp(i->result);
        return true;
    }
    // Both the local pointer's initialization and the controlling bound
    // have to hold. The latter comes from the exact CFG proven below.
    bool read_byte(Home h,Value base,Value index,Value& out) {
        const auto* addr=take(Opcode::Index,ch_,ir_model::IPK_ARRAY_ELEMENT);
        if(!addr||!operands(*addr,base,index))return false;
        const auto at=id_;
        aliases_.address[at]=true;
        const auto* read=take(Opcode::Load,ch_);
        if(!read||!operands(*read,Value::temp(addr->result)))return false;
        aliases_.read_owner[id_]=homes_[h].index;
        effects_.evidence.push_back({id_,h==Key?Access::Key:Access::Text,at});
        ++effects_.reads;
        out=Value::temp(read->result);
        return true;
    }
    bool increment() {
        Value v;
        return load(Cursor,v)&&binary(Bin::Add,v,Value::none(),v)&&store(Cursor,word_,v);
    }

    bool spelling() {
        Value key;
        if(!parameter(Key,byte_)||!load(Key,key)||!advance())return false;
        const unsigned count=plan_.words.size()-1;
        const auto* sw=take(Opcode::Switch,none_,0,count*2);
        if(!sw||!operands(*sw,key,sw->ops[1]))return false;
        ++effects_.switches;
        // Case order is not ordinal order. Every selector must appear once.
        bool seen[256]{};
        for(unsigned j=0;j<=count;++j) {
            unsigned ordinal=count;
            Value target=sw->ops[1];
            if(j<count) {
                const auto k=sw->extra_first+2*j;
                const auto v=b_.operands[k];
                if(!v.is(ValueKind::Integer)||v.index>=b_.literals.size()||
                   b_.literals[v.index].low>=count)return false;
                ordinal=unsigned(b_.literals[v.index].low);
                if(!number(v,ordinal)||seen[ordinal])return false;
                seen[ordinal]=true;
                ++effects_.cases;
                target=b_.operands[k+1];
            }
            Value word;
            if(!enter(target)||!address(plan_.spelling_literals[ordinal],word)||!ret(ptr_,word))return false;
        }
        return true;
    }
    bool remaining(Value& result) {
        Value size,start;
        return load(Size,size)&&load(Start,start)&&binary(Bin::Sub,size,start,result);
    }
    bool key_byte(Value& result) {
        Value base,i;
        return load(Key,base)&&load(Cursor,i)&&read_byte(Key,base,i,result);
    }
    // The dominating unsigned guard makes size - start defined without
    // wrap. At the header i <= remaining and i <= strlen(key). The only
    // backedge increments i after the NUL, extent and byte checks. Thus
    // start+i is strictly below size when used, and neither addition wraps.
    bool matches() {
        if(!parameter(Bytes,ptr_)||!parameter(Size,word_)||!parameter(Start,word_)||
           !parameter(Key,ptr_)||!parameter(Exact,byte_))return false;
        Value a,b,c,yes,no,head,body,done;
        if(!load(Start,a)||!load(Size,b)||!cmp(Pred::Ugt,word_,a,b,c)||!branch(c,yes,no)||
           !enter(yes)||!failure()||!enter(no)||!advance()||!zero(a)||!store(Cursor,word_,a)||
           !jump(head)||!enter(head)||!key_byte(a)||!convert(ConvertOp::SExt,i32_,ch_,a,b)||
           !cmp(Pred::Ne,i32_,b,Value::none(),c)||!branch(c,body,done))return false;
        Value short_input,check,mismatch,again,back;
        if(!enter(body)||!load(Cursor,a)||!remaining(b)||!cmp(Pred::Eq,word_,a,b,c)||
           !branch(c,short_input,check)||!enter(check))return false;
        Value payload,byte,other;
        if(!load(Bytes,payload)||!load(Start,a)||!load(Cursor,b)||!binary(Bin::Add,a,b,c)||
           !read_byte(Bytes,payload,c,byte)||!key_byte(other)||
           !convert(ConvertOp::SExt,i32_,ch_,byte,a)||!convert(ConvertOp::SExt,i32_,ch_,other,b)||
           !cmp(Pred::Ne,i32_,a,b,c)||!branch(c,mismatch,again)||!(mismatch==short_input)||
           !enter(short_input)||!failure()||!enter(again)||!advance()||!increment()||
           !jump(back)||!(back==head))return false;
        Value loose,exact,join,other_join;
        return enter(done)&&load(Exact,a)&&cmp(Pred::Eq,byte_,a,Value::none(),c)&&branch(c,loose,exact)&&
               enter(loose)&&store(Joined,word_,Value::none(),1)&&jump(join)&&
               enter(exact)&&load(Cursor,a)&&remaining(b)&&cmp(Pred::Eq,word_,a,b,c)&&
               store(Joined,word_,c)&&jump(other_join)&&join==other_join&&
               enter(join)&&load(Joined,a)&&convert(ConvertOp::Trunc,byte_,word_,a,b)&&ret(byte_,b);
    }
    bool success(uint32_t ordinal) {
        Value output;
        if(ordinal>=plan_.words.size()-1||!load(Output,output))return false;
        const auto* write=take(Opcode::Store,byte_);
        if(!write||!operands(*write,write->ops[0],output)||!number(write->ops[0],ordinal))return false;
        // Reading the reference requires an initialized local address.
        // Writing its referent must never kill a local-slot fact.
        aliases_.parser_output_store[id_]=true;
        aliases_.call_reads[id_].push_back(homes_[Output].index);
        effects_.evidence.push_back({id_,Access::Output,ordinal});
        ++effects_.writes;
        return ret(byte_,Value::none(),1);
    }
    const Value* call(InstId site,SymbolId target,SignatureId signature,uint32_t source,
                      unsigned argc,Value& result,unsigned test=kNoId) {
        const auto& s=p_.signatures[signature];
        const auto* i=take(Opcode::Call,s.result,0,argc);
        if(!i||id_!=site||!operands(*i,Value::symbol(target))||p_.call_boundary(*i)!=&s||
           s.parameter_count!=argc)return nullptr;
        aliases_.proved_calls[id_]=true;
        ++effects_.calls;
        effects_.arguments+=argc;
        effects_.edges.push_back({id_,target,signature,source,argc,test});
        result=Value::temp(i->result);
        return &b_.operands[i->extra_first];
    }
    bool reader(unsigned role,InstId site,Home home,Type type) {
        const auto& f=plan_.readers.methods[role];
        Value receiver,result;
        if(!load(Text,receiver))return false;
        const auto* args=call(site,f.symbol,f.signature,f.source,1,result);
        if(!args||!(args[0]==receiver))return false;
        aliases_.call_reads[id_].push_back(homes_[Text].index);
        return store(home,type,result);
    }
    bool more(Phase phase) const {
        return test_<plan_.tests.size()&&plan_.tests[test_].phase==phase;
    }
    bool predicate(Phase phase,Offset offset,Value& success,Value& failure) {
        if(!more(phase))return false;
        const unsigned row=test_++;
        const auto& test=plan_.tests[row];
        const bool has_result=phase==Phase::Deployment||phase==Phase::Choice;
        if(test.offset!=offset||(has_result?test.result>=plan_.words.size()-1:test.result!=kNoId)||
           test.prefix_length!=(phase==Phase::Prefix?test.key.size():0)||
           (phase==Phase::VendorPrefix&&test.key.size()!=plan_.vendor_start)||
           (phase==Phase::Deployment&&!test.exact))return false;
        Value bytes,size,start,key,result;
        if(!load(Bytes,bytes)||!load(Size,size)||
           !(offset==Offset::Zero?zero(start):load(offset==Offset::Prefix?Prefix:Cursor,start)))return false;
        if(test.ordinal!=kNoId) {
            const auto& f=plan_.spelling;
            const auto* args=call(test.spelling,f.symbol,f.signature,f.source,1,key,row);
            if(!args||!test.exact||test.ordinal!=test.result||!number(args[0],test.ordinal))return false;
        } else if(!address(test.literal,key))return false;
        const auto& f=plan_.matches;
        const auto* args=call(test.call,f.symbol,f.signature,f.source,5,result,row);
        if(!args||!(args[0]==bytes)||!(args[1]==size)||!(args[2]==start)||
           !(args[3]==key)||!number(args[4],test.exact?1:0))return false;
        auto& reads=aliases_.call_reads[id_];
        reads.push_back(homes_[Bytes].index);
        reads.push_back(homes_[Size].index);
        if(offset!=Offset::Zero)reads.push_back(homes_[offset==Offset::Prefix?Prefix:Cursor].index);
        if(phase==Phase::Deployment||phase==Phase::Kernel||
           phase==Phase::VendorPrefix||phase==Phase::VendorTail) {
            Value negated;
            return cmp(Pred::Eq,byte_,result,Value::none(),negated)&&branch(negated,failure,success);
        }
        return branch(result,success,failure);
    }
    bool single(Phase phase,Offset offset,bool exact,bool end,Value& yes,Value& no) {
        return predicate(phase,offset,yes,no)&&plan_.tests[test_-1].exact==exact&&
               plan_.tests[test_-1].group_end==end;
    }
    bool prefix_length() {
        const auto* i=take(Opcode::Const,word_);
        const unsigned length=plan_.tests[test_-1].prefix_length;
        Value value;
        return i&&length&&operands(*i,i->ops[0])&&number(i->ops[0],length+1)&&
               binary(Bin::Sub,Value::temp(i->result),Value::none(),value)&&store(Prefix,word_,value);
    }
    bool prefixes() {
        Value v,yes,no,join,second_yes,second_no,inner,twin,end;
        return zero(v)&&store(Prefix,word_,v)&&single(Phase::Prefix,Offset::Zero,false,false,yes,no)&&
               enter(yes)&&prefix_length()&&jump(join)&&enter(no)&&
               single(Phase::Prefix,Offset::Zero,false,true,second_yes,second_no)&&
               enter(second_yes)&&prefix_length()&&jump(inner)&&enter(second_no)&&jump(twin)&&
               twin==inner&&enter(inner)&&jump(end)&&end==join&&enter(join);
    }
    // Every member of a short-circuit group converges on the same
    // success block. A failed deployment cannot fall through to choices.
    bool group(bool deployment) {
        const auto phase=deployment?Phase::Deployment:Phase::Choice;
        const auto offset=deployment?Offset::Prefix:Offset::Zero;
        if(!more(phase))return false;
        const unsigned result=plan_.tests[test_].result;
        Value common=Value::none(),yes,no;
        do {
            if(!predicate(phase,offset,yes,no)||plan_.tests[test_-1].result!=result)return false;
            if(common.is(ValueKind::None))common=yes;
            else if(!(common==yes))return false;
            if(plan_.tests[test_-1].group_end)break;
            if(!enter(no))return false;
        } while(true);
        if(deployment)return enter(no)&&failure()&&enter(common)&&advance()&&success(result);
        return enter(common)&&success(result)&&enter(no)&&advance();
    }
    bool choices() {
        Value n,z,condition,deploy,other;
        if(!load(Prefix,n)||!zero(z)||!cmp(Pred::Ne,word_,n,z,condition)||!branch(condition,deploy,other)||
           !enter(deploy)||!group(true)||!enter(other)||!advance())return false;
        do {
            if(!group(false))return false;
        } while(more(Phase::Choice));
        return true;
    }

    // Both delimiter reads are dominated by their own unsigned bound.
    // The next cursor can be at most size, even when size is UINT64_MAX.
    bool separator(bool loop,Value& yes,Value& no) {
        Value at,size,c,read,base,byte,extended,skip;
        return load(Cursor,at)&&load(Size,size)&&cmp(Pred::Ult,word_,at,size,c)&&branch(c,read,no)&&
               enter(read)&&load(Bytes,base)&&load(Cursor,at)&&read_byte(Bytes,base,at,byte)&&
               convert(ConvertOp::SExt,i32_,ch_,byte,extended)&&
               cmp(loop?Pred::Ne:Pred::Eq,i32_,extended,Value::none(),c,plan_.separator)&&
               branch(c,yes,skip)&&skip==no;
    }
    bool vendor() {
        Value kernel,vendor,prefix,bad,head,body,done,hit,miss;
        if(!single(Phase::Kernel,Offset::Zero,true,true,kernel,vendor)||!enter(vendor)||
           !single(Phase::VendorPrefix,Offset::Zero,false,true,prefix,bad)||!enter(bad)||!failure()||
           !enter(prefix)||!advance()||!store(Start,word_,Value::none(),plan_.vendor_start)||
           !store(Cursor,word_,Value::none(),plan_.vendor_start)||!jump(head)||!enter(head)||
           !separator(true,body,done)||!enter(body)||
           !single(Phase::VendorLoop,Offset::Vendor,false,true,hit,miss))return false;
        Value at,c,refuse,stop,final,back;
        if(!enter(hit)||!load(Cursor,at)||!cmp(Pred::Ne,word_,at,Value::none(),c,plan_.vendor_start)||
           !branch(c,refuse,stop)||!enter(refuse)||!failure()||!enter(stop)||!advance()||
           !jump(final)||!(final==done)||!enter(miss)||!advance()||!increment()||
           !jump(back)||!(back==head)||!enter(done))return false;
        Value consume,skip,tail,other_tail,ok,next,also,failed,join,other_join;
        return separator(false,consume,skip)&&enter(consume)&&increment()&&jump(tail)&&
               enter(skip)&&jump(other_tail)&&tail==other_tail&&enter(tail)&&
               single(Phase::VendorTail,Offset::Vendor,true,false,ok,next)&&enter(next)&&
               single(Phase::VendorTail,Offset::Vendor,false,true,also,failed)&&ok==also&&
               enter(failed)&&failure()&&enter(ok)&&advance()&&jump(join)&&
               enter(kernel)&&jump(other_join)&&join==other_join&&enter(join)&&success(plan_.linux_result);
    }
    bool parse() {
        aliases_.parser_output_store.assign(b_.instructions.size(),false);
        return parameter(Text,ptr_)&&parameter(Output,ptr_)&&
               reader(NativeStringContracts::Data,plan_.data_call,Bytes,ptr_)&&
               reader(NativeStringContracts::Size,plan_.size_call,Size,word_)&&
               prefixes()&&choices()&&vendor()&&test_==plan_.tests.size();
    }
public:
    ParserProjection(const Program& p,const FunctionBody& body,const NativeParserContracts& t,ParserRole r)
        :p_(p),b_(body),plan_(t),role_(r) {}
    LowirSlotInitPartitions run(NativeParserEffects& out) {
        const auto n=b_.instructions.size();
        auto fail=[&](const char* why) {
            LowirSlotInitPartitions g;
            g.unsupported=why;
            g.unsupported_inst=id_;
            return g;
        };
        if(!n||n>8192||b_.pointer_bytes!=8||b_.temps.size()<b_.parameter_count||
           b_.temps.size()>n+b_.parameter_count||b_.slots.size()!=(role_==ParserRole::Spelling?1u:7u)||
           b_.blocks.empty()||b_.blocks.size()>1024||b_.layout.size()!=b_.blocks.size()||
           b_.operands.size()>2048||b_.literals.size()>2048||!b_.code_labels.empty()||
           !b_.argument_facts.empty())return fail("unsupported bounded parser body");
        visited_.assign(n,false);
        entered_.assign(b_.blocks.size(),false);
        operands_.assign(b_.operands.size(),false);
        definitions_=b_.parameter_count;
        aliases_.address.assign(n,false);
        aliases_.field_access.assign(n,kNoId);
        aliases_.proved_calls.assign(n,false);
        aliases_.borrowed_load.assign(n,false);
        aliases_.call_reads.resize(n);
        aliases_.read_owner.assign(n,kNoId);
        if(!enter(Value::block(b_.layout.front())))return fail("invalid parser entry");
        if(role_==ParserRole::Spelling) {
            if(!spelling())return fail("enum spelling selector, literal or return differs");
        } else if(role_==ParserRole::Matches) {
            if(!matches())return fail("counted matcher bounds, byte comparison or cursor differs");
        } else if(!parse())return fail("parser choices, offsets, bounds or result differ");
        if(steps_!=n||blocks_!=b_.blocks.size()||definitions_!=b_.temps.size()||
           extras_!=b_.operands.size()||slots_!=b_.slots.size()||effects_.inputs!=b_.parameter_count)
            return fail("unobserved parser state or instruction");
        auto graphs=lower_slot_init_partitions_impl(b_,&aliases_);
        if(graphs.supported())out=std::move(effects_);
        return graphs;
    }
};
} // namespace

LowirSlotInitPartitions lower_native_strict_parser_partitions(
    const lowir::Program& p,lowir::SymbolId id,const NativeParserContracts& t,NativeParserEffects& out) {
    out={};
    if(parser_identities(p,t)&&(id==t.spelling.symbol||id==t.matches.symbol||id==t.parse.symbol)) {
        const auto role=id==t.spelling.symbol?ParserRole::Spelling:id==t.matches.symbol?ParserRole::Matches:ParserRole::Parse;
        return ParserProjection(p,*p.functions[p.symbols[id].detail].body,t,role).run(out);
    }
    LowirSlotInitPartitions failure;
    failure.unsupported="missing or inconsistent parser source, literal or ABI identity";
    return failure;
}
