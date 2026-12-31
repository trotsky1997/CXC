// SPDX-License-Identifier: Apache-2.0
// Independent readback of the fixed System V x64 O0 counted-text parser.
// The driver supplies checked object ids for the literal bytes and LowIR
// identities for the seven roles. This scope has no arbitrary pointer,
// unbounded text input, or indirect transfer outside the spelling table.
bool parser_roles(const ObjectFile& object,const std::vector<MachineFunctionRange>& ranges,
                  const NativeStrictParserMachinePlan& p) {
    if(ranges.size()!=7||p.tests.empty()||p.tests.size()>256||
       p.spelling_literals.size()<2||p.spelling_literals.size()>257||
       p.linux_result>=p.spelling_literals.size()-1||p.separator>127||
       !p.vendor_start||p.vendor_start>INT32_MAX||
       p.heap_offset>INT32_MAX||p.size_offset>INT32_MAX||p.local_offset>INT32_MAX||
       p.heap_offset%8||p.size_offset%8||p.heap_offset==p.size_offset||
       p.local_offset/8==p.heap_offset/8||p.local_offset/8==p.size_offset/8||
       !object.assembly_symbols.empty())return false;
    std::unordered_set<std::string> names;
    std::size_t definitions=0;
    for(const auto& symbol:object.symbols)if(symbol.type==SymbolType::Function)++definitions;
    if(definitions!=ranges.size())return false;
    for(const auto& range:ranges) {
        const auto& t=range.transfers;
        const auto id=range.lowir_symbol;
        if(t.owner!=id||!t.pairs.empty()||t.arithmetic||
           (id!=p.data&&id!=p.size&&id!=p.storage_data&&id!=p.storage_size&&
            id!=p.matches&&id!=p.spelling&&id!=p.parse))return false;
        const auto& sym=object.symbols[range.object_symbol];
        const auto& sec=object.sections[range.section];
        const auto binding=id==p.parse?Binding::Global:id==p.matches?Binding::Local:Binding::Weak;
        const auto* name=object.symbol_name(range.object_symbol);
        if(!*name||!names.insert(name).second||sym.binding!=binding||sym.alternate_entry||
           sym.visibility!=Visibility::Default)return false;
        if(binding==Binding::Weak) {
            if(range.offset||range.size!=sec.size||sec.group>=object.groups.size())return false;
            const auto& group=object.groups[sec.group];
            if(group.signature!=range.object_symbol||group.sections.size()!=1||
               group.sections.front()!=range.section)return false;
        } else if(sec.group!=kNoGroup)return false;
    }
    return true; // check_ranges established seven distinct LowIR and object ids.
}

class ParserReadback {
    const ObjectFile& object_;
    const NativeStrictParserMachinePlan& plan_;
    const MachineFunctionRange& range_;
    const std::vector<uint8_t>& text_;
    const std::vector<const Relocation*>& relocs_;
    const std::unordered_map<uint32_t,const MachineFunctionRange*>& symbols_;
    NativeStrictMachineResult& out_;
    std::size_t& ri_;
    uint64_t at_,end_,code_end_;
    std::size_t calls_=0,test_=0;
    using Phase=ParserPhase;
    using Offset=ParserOffset;
    bool byte(unsigned expected) {
        if(at_>=end_||text_[at_]!=expected)return false;
        ++at_;return true;
    }
    bool dword(uint32_t value) {
        for(unsigned j=0;j<4;++j)if(!byte((value>>(8*j))&255))return false;
        return true;
    }
    bool single(unsigned opcode) {++out_.instructions;return byte(opcode);}
    // Reconstruct the expected operand form, including all REX bits,
    // canonical displacement width and SIB. No segment/size overrides.
    bool encoding(unsigned op,unsigned reg,unsigned base,bool wide,unsigned index=16) {
        const unsigned rex=0x40|(wide?8:0)|(reg>=8?4:0)|(base>=8?1:0)|(index>=8&&index<16?2:0);
        ++out_.instructions;
        return (rex==0x40||byte(rex))&&(op<=255||byte(op>>8))&&byte(op&255);
    }
    bool direct(unsigned op,unsigned reg,unsigned rm,bool wide=true) {
        return encoding(op,reg,rm,wide)&&byte(0xc0|((reg&7)<<3)|(rm&7));
    }
    bool memory(unsigned op,unsigned reg,unsigned base,int32_t disp,bool wide=true) {
        const unsigned low=base&7;
        const unsigned mode=!disp&&low!=5?0:disp>=-128&&disp<=127?1:2;
        if(!encoding(op,reg,base,wide)||!byte((mode<<6)|((reg&7)<<3)|low))return false;
        if(low==4&&!byte(0x24))return false;
        return !mode||(mode==1?byte(uint8_t(disp)):dword(uint32_t(disp)));
    }
    bool indexed(unsigned op,unsigned reg,unsigned base,unsigned index,unsigned scale) {
        return (base&7)!=5&&index!=RSP&&encoding(op,reg,base,true,index)&&
               byte(((reg&7)<<3)|4)&&byte((scale<<6)|((index&7)<<3)|(base&7));
    }
    bool mov(unsigned dst,unsigned src) {return direct(0x8b,dst,src);}
    bool constant(unsigned dst,uint32_t value) {
        if(!value)return direct(0x33,dst,dst,false);
        return (dst<8||byte(0x41))&&single(0xb8+(dst&7))&&dword(value);
    }
    bool compare(unsigned reg,uint32_t value,bool wide) {
        const bool small=value<=127;
        return direct(small?0x83:0x81,7,reg,wide)&&(small?byte(value):dword(value));
    }
    bool home(unsigned reg,int32_t disp) {return memory(0x8b,reg,RBP,disp);}
    bool save(int32_t disp,unsigned reg) {return memory(0x89,reg,RBP,disp);}
    bool init(int32_t disp,uint32_t value) {
        return value<=INT32_MAX&&memory(0xc7,0,RBP,disp)&&dword(value);
    }
    bool increment(int32_t disp,unsigned reg) {
        return home(reg,disp)&&direct(0xff,0,reg)&&save(disp,reg);
    }
    bool push_or_pop(unsigned reg,bool pop) {
        return (reg<8||byte(0x41))&&single((pop?0x58:0x50)+(reg&7));
    }
    bool enter(bool frame) {
        return push_or_pop(RBP,false)&&direct(0x89,RSP,RBP)&&
               (!frame||(direct(0x83,5,RSP)&&byte(16)));
    }
    bool finish(bool frame) {
        return (frame?single(0xc9):push_or_pop(RBP,true))&&single(0xc3);
    }

    // Labels are bound only at the start of the corresponding semantic
    // instruction. All incoming rel8/rel32 edges must agree, including
    // backward edges. Every label is consumed by a matching here().
    struct Label {int64_t target=-1;};
    bool here(Label& l) {
        if(l.target<0)l.target=int64_t(at_);
        return l.target==int64_t(at_);
    }
    bool branch(Label& l,unsigned cc=16) {
        Decoded d;
        if(!Decoder(text_,at_,end_,false).run(d)||
           d.transfer!=(cc==16?Transfer::Jump:Transfer::Conditional))return false;
        if(cc!=16&&text_[at_]!=0x70+cc&&
           !(text_[at_]==0x0f&&text_[at_+1]==0x80+cc))return false;
        const int64_t to=int64_t(d.next)+d.relative;
        if(to<int64_t(range_.offset)||to>=int64_t(end_)||(l.target>=0&&to!=l.target))return false;
        l.target=to;at_=d.next;++out_.instructions;++out_.branch_checks;
        return true;
    }
    bool fixup(unsigned type,uint32_t symbol) {
        if(ri_>=relocs_.size())return false;
        const auto& fix=*relocs_[ri_++];
        return fix.offset==at_&&fix.type==type&&fix.addend==-4&&fix.symbol==symbol&&dword(0);
    }
    bool call(uint32_t id) {
        if(calls_>=range_.transfers.calls.size())return false;
        const auto& site=range_.transfers.calls[calls_++];
        const auto owner=symbols_.find(site.object_symbol);
        if(owner==symbols_.end()||owner->second->lowir_symbol!=id||site.target!=id||site.tail||
           !single(0xe8)||!fixup(R_X86_64_PLT32,site.object_symbol))return false;
        ++out_.branch_checks;return true;
    }
    bool address(unsigned reg,uint32_t symbol) {
        if(!symbol||symbol>=object_.symbols.size())return false;
        const auto& data=object_.symbols[symbol];
        if(data.type!=SymbolType::Object||data.binding!=Binding::Local||data.alternate_entry||
           data.visibility!=Visibility::Default||!data.section||data.section>=object_.sections.size()||
           !data.size||data.size>4096)return false;
        const auto& sec=object_.sections[data.section];
        if(sec.kind!=SectionKind::Rodata||sec.group!=kNoGroup||!sec.relocations.empty()||
           !fits(data.value,data.size,sec.bytes.size())||sec.bytes[data.value+data.size-1])return false;
        for(uint64_t i=1;i<data.size;++i)if(!sec.bytes[data.value+i-1])return false;
        return encoding(0x8d,reg,5,true)&&byte(((reg&7)<<3)|5)&&fixup(R_X86_64_PC32,symbol);
    }

    // The two wrappers preserve the incoming 'this' address and return
    // the delegated accessor's RAX unchanged. The storage extent and the
    // three distinct field offsets come from the typed storage proof.
    bool accessor(uint32_t id) {
        if(id==plan_.data||id==plan_.size)
            return enter(false)&&call(id==plan_.data?plan_.storage_data:plan_.storage_size)&&finish(false);
        if(id==plan_.storage_size)
            return enter(false)&&memory(0x8b,RAX,RDI,int32_t(plan_.size_offset))&&finish(false);
        Label local,join;
        const auto heap=int32_t(plan_.heap_offset);
        return id==plan_.storage_data&&enter(true)&&
               memory(0x83,7,RDI,heap)&&byte(0)&&branch(local,CC_E)&&
               memory(0x8b,R8,RDI,heap)&&save(-8,R8)&&branch(join)&&
               here(local)&&memory(0x8d,R8,RDI,int32_t(plan_.local_offset))&&save(-8,R8)&&
               here(join)&&home(RAX,-8)&&finish(true);
    }

    bool spelling() {
        const uint32_t count=uint32_t(plan_.spelling_literals.size()-1);
        const uint64_t span=uint64_t(count)*4;
        if(span>=range_.size)return false;
        const uint64_t table=end_-span;
        if(table%4)return false;
        Label fallback,leave;
        // All call sites provide an unsigned byte enum in a zero-extended
        // GPR. The unsigned bound dominates the only indexed dword load.
        if(!enter(false)||!compare(RDI,count-1,true)||!branch(fallback,CC_A)||
           !encoding(0x8d,R11,5,true)||!byte(((R11&7)<<3)|5)||
           at_+4>table||!dword(uint32_t(table-at_-4))||
           !indexed(0x63,R10,R11,RDI,2)||!direct(0x01,R11,R10)||
           !direct(0xff,4,R10,false))return false;
        // Ordinals need not follow physical case order. Associate the
        // signed, table-relative destinations with their typed literals.
        // Every case must consume a different table entry at its start.
        std::unordered_map<uint64_t,uint32_t> cases;
        for(uint32_t j=0;j<count;++j) {
            const auto pos=table+4u*j;
            uint32_t bits=0;
            for(unsigned k=0;k<4;++k)bits|=uint32_t(text_[pos+k])<<(k*8);
            const auto target=int64_t(table)+int32_t(bits);
            if(target<int64_t(at_)||target>=int64_t(table)||
               !cases.emplace(uint64_t(target),plan_.spelling_literals[j]).second)return false;
        }
        for(uint32_t j=0;j<count;++j) {
            const auto found=cases.find(at_);
            if(found==cases.end()||!address(RAX,found->second)||!branch(leave))return false;
        }
        if(!here(fallback)||!address(RAX,plan_.spelling_literals.back())||
           !here(leave)||!finish(false)||at_>table||table-at_>=4)return false;
        code_end_=at_;
        out_.table_padding_bytes+=table-at_;
        while(at_<table)if(!byte(0xcc))return false;
        at_=end_;++out_.jump_tables;out_.table_entries+=count;out_.branch_checks+=count;
        return true;
    }

    // bytes = RDI, size = RSI, start = RDX, key = RCX, exact = R8B.
    // i starts at zero. The back edge increments it only after checking
    // i != size - start, so every input read is strictly in range. Each
    // key is an immutable checked NUL-terminated literal. The loop stops
    // before a read past the terminator and neither cursor can wrap.
    bool matches() {
        Label in_bounds,loop,done,fail,next,loose,join,ret;
        if(!enter(true)||!direct(0x39,RSI,RDX)||!branch(in_bounds,CC_BE)||
           !constant(RAX,0)||!branch(ret)||!here(in_bounds)||!init(-8,0))return false;
        if(!here(loop)||!home(R9,-8)||!indexed(0x0fbe,R9,RCX,R9,0)||
           !direct(0x85,R9,R9,false)||!branch(done,CC_E)||
           !home(R9,-8)||!mov(RAX,RSI)||!direct(0x29,RDX,RAX)||
           !direct(0x39,RAX,R9)||!branch(fail,CC_E))return false;
        if(!mov(R9,RDX)||!memory(0x03,R9,RBP,-8)||!indexed(0x0fbe,R9,RDI,R9,0)||
           !home(RAX,-8)||!indexed(0x0fbe,RAX,RCX,RAX,0)||
           !direct(0x39,RAX,R9,false)||!branch(next,CC_E)||
           !here(fail)||!constant(RAX,0)||!branch(ret)||
           !here(next)||!increment(-8,R9)||!branch(loop))return false;
        // exact requires i == size-start. Both arms initialize the
        // result slot, and all false returns explicitly clear EAX.
        return here(done)&&direct(0x84,R8,R8,false)&&branch(loose,CC_E)&&
               home(R8,-8)&&mov(R9,RSI)&&direct(0x29,RDX,R9)&&direct(0x39,R9,R8)&&
               direct(0x0f94,0,R8,false)&&direct(0x0fb6,R8,R8,false)&&save(-16,R8)&&
               branch(join)&&here(loose)&&init(-16,1)&&here(join)&&home(R8,-16)&&
               direct(0x0fb6,R8,R8,false)&&direct(0x8b,RAX,R8,false)&&here(ret)&&finish(true);
    }

    bool more(Phase phase) const {
        return test_<plan_.tests.size()&&plan_.tests[test_].phase==phase;
    }
    // A choice may use an enum spelling via a direct call. A literal
    // always has a relocation, even if multiple occurrences share an id.
    bool predicate(Phase phase,Offset offset) {
        if(!more(phase))return false;
        const auto& row=plan_.tests[test_++];
        const bool by_enum=row.enum_value!=kNone;
        const bool has_result=phase==Phase::Deployment||phase==Phase::Choice;
        if(row.offset_mode!=offset||by_enum==(row.word_object!=kNone)||
           (phase==Phase::Prefix)!=bool(row.prefix_length)||
           (has_result?row.result>=plan_.spelling_literals.size()-1:row.result!=kNone))
            return false;
        if(offset!=Offset::Zero&&!home(RDX,offset==Offset::Prefix?-8:-16))return false;
        if(by_enum) {
            if(phase!=Phase::Choice||row.enum_value>=plan_.spelling_literals.size()-1||
               !constant(RDI,row.enum_value)||!call(plan_.spelling))return false;
        } else {
            if(!address(RCX,row.word_object))return false;
            const auto extent=object_.symbols[row.word_object].size;
            if((phase==Phase::Prefix&&extent-1!=row.prefix_length)||
               (phase==Phase::VendorPrefix&&extent-1!=plan_.vendor_start))return false;
        }
        return mov(RDI,R12)&&mov(RSI,R13)&&(offset!=Offset::Zero||constant(RDX,0))&&
               (!by_enum||mov(RCX,RAX))&&constant(R8,row.exact?1:0)&&
               call(plan_.matches)&&direct(0x84,RAX,RAX,false);
    }
    bool singleton(Phase phase,Offset offset,bool exact) {
        return predicate(phase,offset)&&plan_.tests[test_-1].group_end&&plan_.tests[test_-1].exact==exact;
    }
    bool failure(Label& ret) {return constant(RAX,0)&&branch(ret);}
    bool success(uint32_t result) {
        return memory(0xc6,0,RBX,0,false)&&byte(result)&&constant(RAX,1);
    }
    bool prefixes() {
        Label second,join;
        return init(-8,0)&&predicate(Phase::Prefix,Offset::Zero)&&
               !plan_.tests[0].group_end&&!plan_.tests[0].exact&&branch(second,CC_E)&&
               init(-8,plan_.tests[0].prefix_length)&&branch(join)&&here(second)&&
               singleton(Phase::Prefix,Offset::Zero,false)&&branch(join,CC_E)&&
               init(-8,plan_.tests[1].prefix_length)&&here(join);
    }
    // The deployment branch never falls into generic choices on failure.
    // All group members (including the last) jump on success.
    bool deployment(Label& ret) {
        Label next,yes;
        if(!home(R8,-8)||!direct(0x85,R8,R8)||!branch(next,CC_E)||!more(Phase::Deployment))return false;
        const uint32_t value=plan_.tests[test_].result;
        do {
            if(!predicate(Phase::Deployment,Offset::Prefix)||plan_.tests[test_-1].result!=value||
               !plan_.tests[test_-1].exact||!branch(yes,CC_NE))return false;
        } while(!plan_.tests[test_-1].group_end);
        return failure(ret)&&here(yes)&&success(value)&&branch(ret)&&here(next);
    }
    // One or more alternatives per group. Earlier tests jump on
    // success, the final test skips the write on failure.
    bool choices(Label& ret) {
        if(!more(Phase::Choice))return false;
        do {
            Label next,yes;
            const uint32_t value=plan_.tests[test_].result;
            do {
                if(!predicate(Phase::Choice,Offset::Zero)||plan_.tests[test_-1].result!=value)return false;
                if(plan_.tests[test_-1].group_end)break;
                if(!branch(yes,CC_NE))return false;
            } while(true);
            if(!branch(next,CC_E)||!here(yes)||!success(value)||!branch(ret)||!here(next))return false;
        } while(more(Phase::Choice));
        return true;
    }
    // The only input reads outside matches are dominated by at < size.
    // The back edge increments at only on that path. Each exit from
    // the loop lands on a fresh bound check before reading a delimiter.
    bool separator(Label& done,unsigned cc) {
        return home(R8,-16)&&direct(0x39,R13,R8)&&branch(done,CC_AE)&&
               home(R8,-16)&&indexed(0x0fbe,R8,R12,R8,0)&&compare(R8,plan_.separator,false)&&branch(done,cc);
    }
    bool same_start() {
        const uint32_t start=plan_.vendor_start;
        return start<=127?memory(0x83,7,RBP,-16)&&byte(start):
                          memory(0x81,7,RBP,-16)&&dword(start);
    }
    bool vendor(Label& ret) {
        Label yes,start,loop,divider,advance,tail;
        if(!singleton(Phase::Kernel,Offset::Zero,true)||!branch(yes,CC_NE)||
           !singleton(Phase::VendorPrefix,Offset::Zero,false)||!branch(start,CC_NE)||
           !failure(ret)||!here(start)||!init(-16,plan_.vendor_start))return false;
        if(!here(loop)||!separator(divider,CC_E)||
           !singleton(Phase::VendorLoop,Offset::Vendor,false)||!branch(advance,CC_E)||
           !same_start()||!branch(divider,CC_E)||!failure(ret)||
           !here(advance)||!increment(-16,R8)||!branch(loop))return false;
        if(!here(divider)||!separator(tail,CC_NE)||!increment(-16,R8)||!here(tail))return false;
        do {
            if(!predicate(Phase::VendorTail,Offset::Vendor)||!branch(yes,CC_NE))return false;
        } while(!plan_.tests[test_-1].group_end);
        return test_==plan_.tests.size()&&failure(ret)&&here(yes)&&success(plan_.linux_result);
    }
    bool parse() {
        // The frame holds two disjoint 8-byte homes. Save the four
        // callee-saved registers below them, preserving call alignment.
        Label ret;
        return enter(true)&&push_or_pop(R14,false)&&push_or_pop(R13,false)&&
               push_or_pop(R12,false)&&push_or_pop(RBX,false)&&mov(R14,RDI)&&mov(RBX,RSI)&&
               mov(RDI,R14)&&call(plan_.data)&&mov(R12,RAX)&&
               mov(RDI,R14)&&call(plan_.size)&&mov(R13,RAX)&&
               prefixes()&&deployment(ret)&&choices(ret)&&vendor(ret)&&here(ret)&&
               push_or_pop(RBX,true)&&push_or_pop(R12,true)&&push_or_pop(R13,true)&&
               push_or_pop(R14,true)&&finish(true);
    }
public:
    ParserReadback(const ObjectFile& object,const NativeStrictParserMachinePlan& plan,
        const MachineFunctionRange& range,const std::vector<const Relocation*>& relocs,
        const std::unordered_map<uint32_t,const MachineFunctionRange*>& symbols,
        NativeStrictMachineResult& out,std::size_t& ri)
      : object_(object),plan_(plan),range_(range),text_(object.sections[range.section].bytes),
        relocs_(relocs),symbols_(symbols),out_(out),ri_(ri),at_(range.offset),
        end_(range.offset+range.size),code_end_(end_) {}
    uint64_t offset() const {return at_;}
    bool run() {
        const auto id=range_.lowir_symbol;
        const bool valid=id==plan_.matches?matches():id==plan_.parse?parse():
                         id==plan_.spelling?spelling():accessor(id);
        if(!valid||at_!=end_||calls_!=range_.transfers.calls.size()||
           (ri_<relocs_.size()&&relocs_[ri_]->offset<end_))return false;
        out_.code_bytes+=code_end_-range_.offset;out_.direct_transfer_checks+=calls_;
        ++out_.functions;++out_.transfer_plan_checks;return true;
    }
};
