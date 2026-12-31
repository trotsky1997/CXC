// SPDX-License-Identifier: Apache-2.0
#include "native_strict_heap_sync.h"
#include "native/object/object_file.h"
#include <cstddef>

namespace native::link {
namespace {
using namespace object;
using Bytes=std::vector<uint8_t>;
constexpr uint32_t none=UINT32_MAX;
constexpr uint64_t user_end=uint64_t(1)<<56;
constexpr uint64_t bucket_bytes=24,classes=16;
constexpr uint64_t slot_sizes[classes]={16,32,48,64,96,128,192,256,384,512,768,1024,1536,2048,3072,4096};

uint64_t word(const Bytes& b,uint64_t off,unsigned n) {
    uint64_t value=0;
    for(unsigned k=0;k<n;++k)value|=uint64_t(b[off+k])<<(8*k);
    return value;
}

struct Load {
    uint64_t address=0,offset=0,files=0,memory=0;
    bool covers(uint64_t p,uint64_t count) const {
        return p>=address&&count<=files&&p-address<=files-count;
    }
    uint64_t file(uint64_t p) const {return offset+(p-address);}
};

struct Image {
    const Bytes& bytes;
    Load code{},data{},ro{};
    // Require actual ET_EXEC segment extents for the loaded text, constant
    // table, and zero-filled words. Never take a section name as a mapping.
    bool init() {
        if(bytes.size()<64||word(bytes,0,7)!=0x10102464c457fULL||
           word(bytes,16,4)!=0x3e0002||word(bytes,20,4)!=1||
           word(bytes,52,2)!=64||word(bytes,54,2)!=56)return false;
        const auto p=word(bytes,32,8),n=word(bytes,56,2);
        if(n>32||p<64||p>bytes.size()||n*56>bytes.size()-p)return false;
        for(uint64_t i=0;i<n;++i) {
            auto a=p+i*56;
            auto type=word(bytes,a,4);
            if(type==2||type==3)return false;
            if(type!=1)continue;
            auto flags=word(bytes,a+4,4);
            if(flags<4||flags>6)return false;
            Load& l=flags==5?code:flags==6?data:ro;
            if(l.address)return false;
            l.offset=word(bytes,a+8,8);
            l.address=word(bytes,a+16,8);
            l.files=word(bytes,a+32,8);
            l.memory=word(bytes,a+40,8);
            if(!l.address||l.address>=user_end||l.memory>user_end-l.address||
               l.files>l.memory||l.offset>bytes.size()||l.files>bytes.size()-l.offset||
               word(bytes,a+48,8)!=4096||((l.address|l.offset)&4095))return false;
        }
        return code.files&&ro.files&&data.memory&&code.address+code.memory<=ro.address&&
               ro.address+ro.memory<=data.address&&code.offset+code.files<=ro.offset&&
               ro.offset+ro.files<=data.offset&&code.covers(word(bytes,24,8),1);
    }
};

bool disjoint(uint64_t a,uint64_t n,uint64_t b,uint64_t m) {
    return a+n<=b||b+m<=a;
}

struct Unit {
    const ObjectFile& o;
    uint64_t address;
    uint32_t text=0;
    const Section& section() const {return o.sections[text];}

    // One small O0 code section per input. Every E8 and PC32 operand is a
    // four-byte placeholder. Calls are bound by symbol index, never by a
    // byte search or an assumption about private mangled names.
    bool init(const Image& image) {
        if(o.architecture!=target_model::Architecture::X86_64||
           o.sections.size()>64||o.symbols.size()>256||o.strings.size()>65536)return false;
        for(uint32_t i=1;i<o.sections.size();++i) {
            auto& sec=o.sections[i];
            if(sec.kind!=SectionKind::Text) {
                if(!sec.relocations.empty())return false;
                continue;
            }
            if(text||sec.align!=16||(address&15)||!sec.size||sec.size>65536||
               sec.bytes.size()!=sec.size||sec.group!=kNoGroup||sec.relocations.size()>512||
               !image.code.covers(address,sec.size))return false;
            text=i;
        }
        if(!text)return false;
        auto& sec=section();
        for(uint32_t i=1;i<o.symbols.size();++i) {
            auto& s=o.symbols[i];
            if(s.name>=o.strings.size())return false;
            if(s.section!=text)continue;
            if(s.type!=SymbolType::Function||!s.size||s.size>sec.size||s.value>sec.size-s.size||
               (s.value&15)||s.visibility!=Visibility::Default||s.binding==Binding::Weak||
               s.alternate_entry)return false;
            for(uint32_t j=1;j<i;++j) {
                auto& q=o.symbols[j];
                if(q.section==text&&!disjoint(q.value,q.size,s.value,s.size))return false;
            }
        }
        uint64_t end=0;
        for(const auto& r:sec.relocations) {
            if(r.offset<end||!r.offset||r.offset>sec.size||sec.size-r.offset<4||
               !r.symbol||r.symbol>=o.symbols.size()||r.addend!=-4||word(sec.bytes,r.offset,4))return false;
            if(r.type!=R_X86_64_PC32&&(r.type!=R_X86_64_PLT32||sec.bytes[r.offset-1]!=0xe8))return false;
            end=r.offset+4;
        }
        return true;
    }
    uint32_t named(const char* wanted,bool imported) const {
        uint32_t result=none;
        for(uint32_t i=1;i<o.symbols.size();++i) {
            auto& s=o.symbols[i];
            auto j=s.name;
            std::size_t k=0;
            while(wanted[k]&&j<o.strings.size()&&o.strings[j]==wanted[k]){++j;++k;}
            if(wanted[k]||j==o.strings.size()||o.strings[j])continue;
            if(result!=none||s.binding!=Binding::Global||s.type!=SymbolType::Function||
               s.visibility!=Visibility::Default||s.alternate_entry||
               (imported?(s.section||s.size||s.value):s.section!=text))return none;
            result=i;
        }
        return result;
    }
    uint32_t owner(uint64_t field) const {
        for(uint32_t i=1;i<o.symbols.size();++i) {
            auto& s=o.symbols[i];
            if(s.section==text&&field>s.value&&field+4<=s.value+s.size)return i;
        }
        return none;
    }
    bool calls(uint32_t from,uint32_t target) const {
        for(const auto& r:section().relocations)
            if(r.symbol==target&&r.type==R_X86_64_PLT32&&owner(r.offset)==from)return true;
        return false;
    }
    uint32_t caller(uint32_t target,uint32_t also=none) const {
        uint32_t result=none;
        for(const auto& r:section().relocations)if(r.symbol==target) {
            uint32_t fn=owner(r.offset);
            if(fn==none||r.type!=R_X86_64_PLT32)return none;
            if(also!=none&&!calls(fn,also))continue;
            if(result!=none)return none;
            result=fn;
        }
        return result;
    }
    bool local(uint32_t sym) const {
        return sym<o.symbols.size()&&o.symbols[sym].section==text&&o.symbols[sym].binding==Binding::Local;
    }
    uint64_t location(uint32_t sym) const {return address+o.symbols[sym].value;}
};
// Check each linked PC-relative operand at its actual file offset. Both
// endpoints must lie below user_end, so signed subtraction cannot overflow.
bool reaches(const Image& img,uint64_t place,uint64_t target) {
    if(target>=user_end||!img.code.covers(place,4))return false;
    int64_t distance=int64_t(target)-int64_t(place+4);
    return INT32_MIN<=distance&&distance<=INT32_MAX&&
        word(img.bytes,img.code.file(place),4)==uint32_t(distance);
}

// Verify all host text placement and local call destinations. Only the
// backing-page operations also receive full instruction protocol checks.
bool host_placement(const Unit& host,const Image& img) {
    const auto& sec=host.section();
    std::size_t i=0;
    for(uint64_t pos=0;pos<sec.size;) {
        if(i<sec.relocations.size()&&sec.relocations[i].offset==pos) {
            auto& r=sec.relocations[i++];
            if(r.type!=R_X86_64_PLT32||!host.local(r.symbol)||
               !reaches(img,host.address+pos,host.location(r.symbol)))return false;
            pos+=4;
        } else if(sec.bytes[pos]!=img.bytes[img.code.file(host.address)+pos])return false;
        else ++pos;
    }
    return i==sec.relocations.size();
}

enum Reg:unsigned {ax,cx,dx,bx,sp,bp,si,di,r8,r9,r10,r11,r12,r13,r14,r15};
enum Condition:unsigned {below=0x72,at_least=0x73,equal=0x74,different=0x75,at_most=0x76,above=0x77,nonnegative=0x7d,always=0xeb};

// Replay a bounded instruction grammar for the fixed-frame Course ABI.
// Keep the operand widths, call relocation, concrete target address, and
// physical branch destinations together. No instruction can be skipped or
// counted twice, even where a branch bypasses a failure or trap.
struct Replay {
    const Unit& unit;
    const Image& image;
    HeapSyncCheck& result;
    uint64_t at=0,end=0;
    std::size_t next=0;
    uint64_t labels[16]={},targets[16]={};
    bool good=true;

    Replay(const Unit& u,const Image& i,HeapSyncCheck& r,uint32_t sym)
        :unit(u),image(i),result(r) {
        if(sym>=u.o.symbols.size()||u.o.symbols[sym].section!=u.text){good=false;return;}
        const auto& s=u.o.symbols[sym];
        at=s.value;
        end=at+s.size;
        auto& rel=u.section().relocations;
        while(next<rel.size()&&rel[next].offset<at) {
            if(rel[next].offset+4>at)good=false;
            ++next;
        }
        result.bytes+=uint32_t(s.size);
    }
    void byte(unsigned b) {
        if(!good)return;
        if(at>=end||unit.section().bytes[at]!=uint8_t(b)||
           image.bytes[image.code.file(unit.address)+at]!=uint8_t(b)){good=false;return;}
        ++at;
    }
    void u32(uint32_t v) {for(unsigned shift=0;shift<32;shift+=8)byte(v>>shift);}
    void rex(bool wide,Reg reg,Reg base,Reg index=ax) {
        unsigned prefix=0x40+(wide?8:0)+(reg>=8?4:0)+(index>=8?2:0)+(base>=8?1:0);
        if(prefix!=0x40)byte(prefix);
    }
    void mem(unsigned opcode,Reg reg,Reg base,int d=0,bool wide=true) {
        rex(wide,reg,base);
        byte(opcode);
        byte(((d||(base&7)==bp)?0x40:0)|((reg&7)<<3)|(base&7));
        if((base&7)==sp)byte(0x24);
        if(d||(base&7)==bp)byte(d);
    }
    void load(Reg dst,Reg base,int d=0,bool wide=true) {mem(0x8b,dst,base,d,wide);}
    void store(Reg base,int d,Reg src,bool wide=true) {mem(0x89,src,base,d,wide);}
    void spill(Reg src,int d) {store(bp,d,src);}
    void zero_slot(Reg base,int d,bool wide=true) {mem(0xc7,ax,base,d,wide);u32(0);}
    void test_slot(Reg base,int d) {mem(0x83,di,base,d);byte(0);}
    void indexed(unsigned opcode,Reg reg,Reg base,Reg idx,unsigned scale) {
        rex(true,reg,base,idx);byte(opcode);byte(((reg&7)<<3)|4);byte(scale*64+((idx&7)<<3)+(base&7));
    }
    void rr(unsigned opcode,Reg reg,Reg other,bool wide=true) {
        rex(wide,reg,other);byte(opcode);byte(0xc0|((reg&7)<<3)|(other&7));
    }
    void mov(Reg dst,Reg src,bool wide=true) {rr(0x8b,dst,src,wide);}
    void test(Reg r,bool wide=true) {rr(0x85,r,r,wide);}
    void zero(Reg r) {rr(0x33,r,r,false);}
    void value(Reg r,unsigned v) {rex(false,ax,r);byte(0xb8+(r&7));u32(v);}
    void push(Reg r) {rex(false,ax,r);byte(0x50+(r&7));}
    void pop(Reg r) {rex(false,ax,r);byte(0x58+(r&7));}
    void reserve(unsigned n) {rr(0x83,bp,sp);byte(n);}
    void release(unsigned n) {rr(0x83,ax,sp);byte(n);}
    void enter(unsigned n=0) {push(bp);rr(0x89,sp,bp);if(n)reserve(n);}
    void leave(bool frame=true) {if(frame)byte(0xc9);else pop(bp);byte(0xc3);}
    void trap() {byte(0x0f);byte(0x0b);}
    void mark(unsigned slot) {
        if(slot>=16||labels[slot]){good=false;return;}
        labels[slot]=at+1;
    }
    void branch(Condition cc,unsigned slot) {
        if(!good||at>=end||slot>=16){good=false;return;}
        bool long_form=unit.section().bytes[at]==(cc==always?0xe9:0x0f);
        if(!long_form)byte(cc);
        else if(cc==always)byte(0xe9);
        else {byte(0x0f);byte(cc+0x10);}
        unsigned width=long_form?4:1;
        if(!good||end-at<width){good=false;return;}
        auto encoded=word(unit.section().bytes,at,width);
        int64_t dest=int64_t(at+width)+(long_form?int32_t(encoded):int8_t(encoded));
        if(dest<0||uint64_t(dest)>=end||(targets[slot]&&targets[slot]!=uint64_t(dest)+1)){
            good=false;return;
        }
        targets[slot]=uint64_t(dest)+1;
        if(long_form)u32(uint32_t(encoded));else byte(unsigned(encoded));
        ++result.branches;
    }
    void field(uint32_t type,uint32_t& symbol,uint64_t target) {
        auto& rel=unit.section().relocations;
        if(!good||next==rel.size()||end-at<4){good=false;return;}
        auto& fix=rel[next++];
        if(fix.offset!=at||fix.type!=type||(symbol!=none&&symbol!=fix.symbol)){good=false;return;}
        symbol=fix.symbol;
        if(!target) {
            if(!unit.local(symbol)){good=false;return;}
            target=unit.location(symbol);
        }
        if(!reaches(image,unit.address+at,target)){good=false;return;}
        at+=4;
    }
    void call(uint32_t& symbol,uint64_t target=0) {
        byte(0xe8);field(R_X86_64_PLT32,symbol,target);++result.direct_calls;
    }
    void reference(uint32_t& symbol,uint64_t target) {
        // lea symbol(%rip),r8
        byte(0x4c);byte(0x8d);byte(0x05);field(R_X86_64_PC32,symbol,target);
    }
    bool finish() {
        auto& rel=unit.section().relocations;
        if(!good||at!=end||(next<rel.size()&&rel[next].offset<end))return false;
        for(unsigned i=0;i<16;++i)if(labels[i]!=targets[i])return false;
        ++result.bodies;
        return true;
    }
};

// The futex ABI uses register r10 for syscall argument four, not rcx.
// The helper also accepts a seventh C argument on the caller's stack.
bool syscall_body(Replay& m) {
    m.enter(96);
    m.load(ax,bp,16);m.spill(ax,-16);m.mov(r11,ax);
    m.mem(0x8d,ax,bp,-8);m.spill(ax,-24);
    constexpr Reg args[]={di,si,dx,cx,r8,r9,r11};
    constexpr Reg kernel[]={ax,di,si,dx,r10,r8,r9};
    for(int i=0;i<7;++i)m.spill(args[i],-40-8*i);
    for(int i=0;i<7;++i)m.load(kernel[i],bp,-40-8*i);
    m.byte(0x0f);m.byte(0x05);++m.result.local_syscalls;
    m.spill(ax,-32);m.load(r10,bp,-24);m.load(r11,bp,-32);
    m.store(r10,0,r11);m.load(ax,bp,-8);
    m.leave();
    return m.finish();
}

void futex_call(Replay& m,uint32_t& kernel) {
    // Zero timeout, uaddr2 and val3. The call must be local to sync.obj.
    m.zero(r8);m.zero(r9);m.zero(r11);m.store(sp,0,r11);
    m.call(kernel);m.release(16);
}
bool wait_body(Replay& m,uint32_t& kernel) {
    m.enter(16);
    m.value(dx,128);m.mov(cx,si);m.mov(si,di);m.value(di,202);
    futex_call(m,kernel);
    m.mov(r8,ax);m.test(r8);m.branch(nonnegative,0);
    m.rr(0x83,di,r8);m.byte(-4);m.branch(equal,0);  // EINTR
    m.rr(0x83,di,r8);m.byte(-11);m.branch(equal,0); // EAGAIN
    m.trap();m.trap();
    m.mark(0);m.leave(false);
    return m.finish();
}
bool wake_body(Replay& m,uint32_t& kernel) {
    m.enter(8);m.push(bx);m.mov(bx,di);
    m.byte(0x40);m.rr(0x84,si,si,false); // bool is carried in sil
    m.branch(equal,0);m.mem(0xc7,ax,bp,-8,false);m.u32(INT32_MAX);
    m.branch(always,1);m.mark(0);m.mem(0xc7,ax,bp,-8,false);m.u32(1);
    m.mark(1);m.mem(0x63,cx,bp,-8); // sign-extend wake count
    m.reserve(16);m.value(di,202);m.mov(si,bx);m.value(dx,129);
    futex_call(m,kernel);
    m.test(ax);m.branch(nonnegative,2);m.trap();m.trap();
    m.mark(2);m.pop(bx);m.leave();
    return m.finish();
}

bool lock_body(Replay& m,uint32_t wait_import,uint64_t wait) {
    m.enter(8);m.push(bx);m.mov(bx,di);
    m.zero_slot(bp,-8,false);m.value(cx,1);m.load(ax,bp,-8,false);
    // LOCK CMPXCHG dword ptr [rbx],ecx. Success is the only fast exit.
    m.byte(0xf0);m.byte(0x0f);m.mem(0xb1,cx,bx,0,false);
    m.store(bp,-8,ax,false);
    m.byte(0x41);m.byte(0x0f);m.byte(0x94);m.byte(0xc0);
    m.byte(0x45);m.byte(0x0f);m.byte(0xb6);m.byte(0xc0);
    m.test(r8);m.branch(different,0);
    // XCHG with memory is atomic. Enter only for an old value of zero.
    // A woken or interrupted waiter must recheck the state.
    m.mark(1);m.value(r8,2);m.mem(0x87,r8,bx,0,false);m.mov(r8,r8,false);
    m.test(r8,false);m.branch(equal,0);
    m.mov(di,bx);m.value(si,2);m.call(wait_import,wait);
    m.branch(always,1);
    m.mark(0);m.pop(bx);m.leave();
    return m.finish();
}
bool unlock_body(Replay& m,uint32_t wake_import,uint64_t wake) {
    m.enter(8);m.push(bx);m.mov(bx,di);
    m.zero(r8);m.mem(0x87,r8,bx,0,false);m.mov(r8,r8,false);
    m.rr(0x83,di,r8,false);m.byte(2);m.branch(different,0);
    // Wake exactly one after changing state 2 to unlocked.
    m.mov(di,bx);m.zero(si);m.call(wake_import,wake);
    m.mark(0);m.pop(bx);m.leave();
    return m.finish();
}

// Match both actual critical sections, including the early return when a
// page cannot be acquired. Discover helper identities through the observed
// relocations, then check each helper independently. The page backing calls
// leave this protocol at the selected host.obj entrypoints.
struct Roles {
    uint32_t lock=none,unlock=none,alloc=none,free=none;
    uint32_t capacity=none,attach=none,detach=none,init=none;
    uint32_t sizes=none,buckets=none;
    uint64_t allocate_address=0,release_address=0;
    const HeapSyncPlacements& placement;
    explicit Roles(const HeapSyncPlacements& p):placement(p){}
};

void begin_page(Replay& m,unsigned local_bytes) {
    m.enter(local_bytes);
    m.push(r15);m.push(r14);m.push(r13);m.push(r12);m.push(bx);
}
void end_page(Replay& m) {
    m.pop(bx);m.pop(r12);m.pop(r13);m.pop(r14);m.pop(r15);m.leave();
}
void bucket_lock(Replay& m,Roles& ids,Reg index,Reg owner) {
    // (index + 2*index)<<3 == sizeof(Bucket)*index.
    m.reference(ids.buckets,ids.placement.buckets);++m.result.bucket_references;
    m.mov(r9,index);m.indexed(0x8d,r9,r9,r9,1);m.rr(0xc1,sp,r9);m.byte(3);
    m.indexed(0x8d,owner,r8,r9,0);
    m.mov(di,owner);m.call(ids.lock);++m.result.lock_calls;
}
void bucket_unlock(Replay& m,Roles& ids,Reg owner) {
    m.mov(di,owner);m.call(ids.unlock);++m.result.unlock_calls;
}

bool acquire_body(Replay& m,Roles& ids) {
    begin_page(m,40);m.mov(bx,di);m.mov(r12,si);
    m.reference(ids.sizes,ids.placement.sizes);m.value(r13,16);m.indexed(0x03,r13,r8,bx,3);
    bucket_lock(m,ids,bx,r14);
    m.load(r8,r14,8);m.spill(r8,-8);m.test_slot(bp,-8);m.branch(different,0);
    m.load(r8,r14,16);m.spill(r8,-8);m.zero_slot(r14,16);
    m.test_slot(bp,-8);m.branch(different,1);
    m.value(di,65536-64);m.value(si,16);m.call(ids.alloc,ids.allocate_address);
    m.spill(ax,-16);m.test_slot(bp,-16);m.branch(different,2);
    bucket_unlock(m,ids,r14);m.zero(ax);m.branch(always,3);
    // Construct Page{nullptr,nullptr,nullptr,index,0,0} in the new mapping.
    m.mark(2);m.load(r15,bp,-16);m.reserve(16);m.mov(di,r15);
    m.zero(si);m.zero(dx);m.zero(cx);m.mov(r8,bx);m.zero(r9);m.zero(r11);
    m.store(sp,0,r11);m.call(ids.init);m.release(16);m.spill(r15,-8);
    m.mark(1);m.load(si,bp,-8);m.mov(di,r14);m.call(ids.attach);
    m.mark(0);m.load(r8,bp,-8);m.load(r8,r8,16);m.spill(r8,-24);
    m.test_slot(bp,-24);m.branch(equal,4);
    m.load(r8,bp,-8);m.load(si,bp,-24);m.load(r11,si);m.store(r8,16,r11);
    m.branch(always,5);
    // First use of a slot at Page + 48 + used*stride.
    m.mark(4);m.load(r8,bp,-8);m.load(r9,bp,-8);m.load(r9,r9,32);
    m.byte(0x4d);m.byte(0x0f);m.byte(0xaf);m.byte(0xcd);
    m.byte(0x4f);m.byte(0x8d);m.byte(0x4c);m.byte(0x08);m.byte(48);
    m.spill(r9,-24);m.load(r8,bp,-8);m.load(r9,r8,32);
    m.rr(0xff,ax,r9);m.store(r8,32,r9);
    m.mark(5);m.load(r8,bp,-8);m.load(bx,r8,40);m.rr(0xff,ax,bx);m.store(r8,40,bx);
    m.mov(di,r13);m.call(ids.capacity);m.rr(0x39,ax,bx);m.branch(different,6);
    m.load(si,bp,-8);m.mov(di,r14);m.call(ids.detach);
    m.mark(6);bucket_unlock(m,ids,r14);
    // The private slot record is published only after releasing the bucket.
    m.load(r8,bp,-8);m.spill(r8,-40);m.spill(r12,-32);m.load(di,bp,-24);
    m.byte(0x0f);m.mem(0x10,di,bp,-40,false); // movups into xmm7
    m.byte(0x0f);m.mem(0x11,di,di,0,false);
    m.load(r8,bp,-24);m.mem(0x8d,r8,r8,16);m.mov(ax,r8);
    m.mark(3);end_page(m);
    return m.finish();
}
bool recycle_body(Replay& m,Roles& ids) {
    begin_page(m,8);m.mov(r12,di);m.mov(bx,si);m.load(r14,r12,24);
    bucket_lock(m,ids,r14,r13);
    m.load(r15,r12,40);m.reference(ids.sizes,ids.placement.sizes);
    m.value(di,16);m.indexed(0x03,di,r8,r14,3);m.call(ids.capacity);
    m.rr(0x39,ax,r15);m.branch(different,0);
    m.mov(di,r13);m.mov(si,r12);m.call(ids.attach);
    m.mark(0);m.load(r11,r12,16);m.store(bx,0,r11);m.store(r12,16,bx);
    m.zero_slot(bp,-8);m.load(r8,r12,40);m.rr(0xff,cx,r8);m.store(r12,40,r8);
    m.test(r8);m.branch(different,1);
    m.mov(di,r13);m.mov(si,r12);m.call(ids.detach);
    m.load(r8,r13,16);m.spill(r8,-8);m.store(r13,16,r12);
    m.mark(1);bucket_unlock(m,ids,r13);
    // Retired page release follows unlock on every path.
    m.test_slot(bp,-8);m.branch(equal,2);m.load(di,bp,-8);m.call(ids.free,ids.release_address);
    m.mark(2);end_page(m);
    return m.finish();
}

bool attach_body(Replay& m) {
    m.enter();m.zero_slot(si,8);m.load(r8,di,8);m.store(si,0,r8);
    m.test_slot(si,0);m.branch(equal,0);
    m.load(r8,si);m.store(r8,8,si);m.mark(0);m.store(di,8,si);m.leave(false);
    return m.finish();
}
bool detach_body(Replay& m) {
    m.enter();m.test_slot(si,8);m.branch(equal,0);
    m.load(r8,si);m.load(r9,si,8);m.store(r9,0,r8);m.branch(always,1);
    m.mark(0);m.load(r8,si);m.store(di,8,r8);
    m.mark(1);m.test_slot(si,0);m.branch(equal,2);
    m.load(r8,si,8);m.load(r9,si);m.store(r9,8,r8);m.mark(2);m.leave(false);
    return m.finish();
}
bool page_body(Replay& m) {
    m.enter(16);m.load(ax,bp,16);m.spill(ax,-8);
    m.store(di,0,si);m.store(di,8,dx);m.store(di,16,cx);
    m.store(di,24,r8);m.store(di,32,r9);m.mov(r11,ax);m.store(di,40,r11);
    m.leave();
    return m.finish();
}
bool capacity_body(Replay& m) {
    m.enter();m.value(ax,65536-64-48);m.zero(dx);
    m.rr(0xf7,si,di); // unsigned (page_bytes-sizeof(Page)) / stride
    m.leave(false);return m.finish();
}


// Complete backing-page dispatch under the heap lock. In particular,
// allocation must not reenter malloc, TLS or a throwable C++ handler.
bool extent_body(Replay& m) {
    m.enter();
    m.byte(0x49);m.byte(0xbb);m.u32(UINT32_MAX);m.u32(INT32_MAX);
    m.rr(0x39,r11,di);m.branch(above,0);
    m.byte(0x49);m.byte(0xb8);m.u32(UINT32_MAX);m.u32(INT32_MAX);
    m.rr(0x29,di,r8);m.rr(0x39,r8,si);m.branch(at_most,1);
    m.mark(0);m.zero(ax);m.branch(always,2);
    m.mark(1);m.rr(0x01,si,di);m.mov(ax,di);
    m.mark(2);m.leave(false);
    return m.finish();
}
bool map_body(Replay& m,uint32_t& extent,uint32_t& kernel) {
    m.enter(80);m.spill(di,-8);m.spill(si,-16);
    m.test_slot(bp,-16);m.branch(equal,0);
    m.load(r8,bp,-16);m.load(r9,bp,-16);m.rr(0xff,cx,r9);m.rr(0x21,r9,r8);
    m.test(r8);m.branch(equal,1);
    m.mark(0);m.zero(ax);m.branch(always,2);
    m.mark(1);m.load(r8,bp,-16);m.rr(0x83,di,r8);m.byte(8);m.branch(at_least,3);
    m.mem(0xc7,ax,bp,-16);m.u32(8);
    m.mark(3);m.test_slot(bp,-8);m.branch(different,4);
    m.mem(0xc7,ax,bp,-8);m.u32(1);
    m.mark(4);m.load(r8,bp,-16);m.rr(0xff,cx,r8);m.rr(0x83,ax,r8);m.byte(24);m.spill(r8,-24);
    m.load(di,bp,-8);m.load(si,bp,-24);m.call(extent);m.spill(ax,-32);
    m.test_slot(bp,-32);m.branch(different,5);m.zero(ax);m.branch(always,2);
    // mmap(NULL, checked_length, RW, PRIVATE|ANONYMOUS, -1, 0).
    m.mark(5);m.load(dx,bp,-32);m.reserve(16);m.value(di,9);m.zero(si);
    m.value(cx,3);m.value(r8,0x22);m.rr(0xc7,ax,r9);m.u32(UINT32_MAX);
    m.zero(r11);m.store(sp,0,r11);m.call(kernel);m.release(16);m.spill(ax,-40);
    m.test_slot(bp,-40);m.branch(nonnegative,6);m.zero(ax);m.branch(always,2);
    m.mark(6);m.load(r8,bp,-40);m.spill(r8,-48);
    m.load(r8,bp,-48);m.mem(0x03,r8,bp,-24);m.load(r9,bp,-16);
    m.rr(0xff,cx,r9);m.rr(0xf7,dx,r9);m.rr(0x21,r9,r8);m.spill(r8,-56);
    // Store Block{base, extent, requested} immediately before the user pointer.
    m.load(r8,bp,-48);m.spill(r8,-80);m.load(r8,bp,-32);m.spill(r8,-72);
    m.load(r8,bp,-8);m.spill(r8,-64);m.load(r8,bp,-56);m.rr(0x83,bp,r8);m.byte(24);
    m.byte(0x0f);m.mem(0x10,di,bp,-80,false);
    m.byte(0x41);m.byte(0x0f);m.byte(0x11);m.byte(0x38);
    m.load(r11,bp,-64);m.store(r8,16,r11);m.load(ax,bp,-56);
    m.mark(2);m.leave();
    return m.finish();
}
bool block_body(Replay& m) {
    m.enter(16);m.spill(di,-8);
    m.byte(0x0f);m.mem(0x10,di,si,-24,false);
    m.byte(0x0f);m.mem(0x11,di,di,0,false);
    m.load(r11,si,-8);m.store(di,16,r11);m.load(ax,bp,-8);m.leave();
    return m.finish();
}
bool unmap_body(Replay& m,uint32_t& block,uint32_t& kernel) {
    m.enter(24);m.push(bx);m.mov(bx,di);m.test(bx);m.branch(different,0);m.branch(always,1);
    // Read the same 24-byte block through the hidden sret operand.
    m.mark(0);m.mem(0x8d,di,bp,-24);m.mov(si,bx);m.call(block);
    m.load(si,bp,-24);m.load(dx,bp,-16);m.reserve(16);m.value(di,11);
    m.zero(cx);m.zero(r8);m.zero(r9);m.zero(r11);m.store(sp,0,r11);m.call(kernel);
    m.release(16);m.mark(1);m.pop(bx);m.leave();
    return m.finish();
}

// Replay the public allocation and free roots as well. This is what gives
// acquire its size-class range on this path. The free root still requires
// a valid, uniquely-owned live pointer (a source-level obligation).
bool malloc_body(Replay& m,uint32_t& allocator) {
    m.enter();m.value(si,16);m.call(allocator);m.leave(false);
    return m.finish();
}
bool aligned_body(Replay& m,uint32_t& allocator) {
    m.enter();m.push(r12);m.push(bx);m.mov(bx,di);m.mov(r12,si);
    m.test(bx);m.branch(equal,0);
    m.mov(r8,bx);m.rr(0xff,cx,r8);m.rr(0x21,bx,r8);m.test(r8);m.branch(different,0);
    m.mov(ax,r12);m.zero(dx);m.rr(0xf7,si,bx);m.test(dx);m.branch(equal,1);
    m.mark(0);m.zero(ax);m.branch(always,2);
    m.mark(1);m.mov(di,r12);m.mov(si,bx);m.call(allocator);
    m.mark(2);m.pop(bx);m.pop(r12);m.leave();
    return m.finish();
}
void max_extent(Replay& m) {
    // Limit to at most 56 bits before applying the direct-allocation tag.
    m.byte(0x49);m.byte(0xb9);m.u32(UINT32_MAX);m.u32((1u<<24)-1);
}
void direct_tag(Replay& m) {
    m.byte(0x49);m.byte(0xbb);m.u32(0);m.u32(1u<<31);
}
bool allocate_body(Replay& m,Roles& ids,uint32_t acquire) {
    m.enter(56);m.push(bx);m.mov(bx,di);m.spill(si,-8);
    m.mem(0x83,di,bp,-8);m.byte(16);m.branch(above,0);
    m.zero_slot(bp,-16);
    // Exactly the same size table that determines the stride and capacity.
    m.mark(1);m.mem(0x83,di,bp,-16);m.byte(classes);m.branch(at_least,2);
    m.reference(ids.sizes,ids.placement.sizes);m.load(r9,bp,-16);
    m.indexed(0x8b,r8,r8,r9,3);m.rr(0x39,bx,r8);m.branch(below,3);
    m.load(di,bp,-16);m.mov(si,bx);m.call(acquire);m.branch(always,4);
    m.mark(3);m.load(r8,bp,-16);m.rr(0xff,ax,r8);m.spill(r8,-16);m.branch(always,1);
    m.mark(2);m.mem(0xc7,ax,bp,-8);m.u32(16);
    // For direct allocations, check align <= max/2, n <= max - 2*align
    // and remaining >= 64 before adding a nonzero payload and alignment.
    m.mark(0);m.load(r8,bp,-8);max_extent(m);m.rr(0xd1,bp,r9);
    m.rr(0x39,r9,r8);m.branch(above,5);
    m.load(r8,bp,-8);m.rr(0xd1,sp,r8);max_extent(m);
    m.rr(0x29,r8,r9);m.rr(0x39,r9,bx);m.branch(above,5);
    m.load(r8,bp,-8);m.rr(0xd1,sp,r8);max_extent(m);
    m.rr(0x29,r8,r9);m.rr(0x29,bx,r9);m.rr(0x83,di,r9);m.byte(64);m.branch(at_least,6);
    m.mark(5);m.zero(ax);m.branch(always,4);
    m.mark(6);m.test(bx);m.branch(equal,7);m.spill(bx,-32);m.branch(always,8);
    m.mark(7);m.mem(0xc7,ax,bp,-32);m.u32(1);
    m.mark(8);m.load(r8,bp,-32);m.mem(0x03,r8,bp,-8);m.load(si,bp,-8);
    m.mov(di,r8);m.call(ids.alloc,ids.allocate_address);m.spill(ax,-24);
    m.test_slot(bp,-24);m.branch(different,9);m.zero(ax);m.branch(always,4);
    m.mark(9);m.load(r8,bp,-24);m.load(r9,bp,-8);m.indexed(0x8d,r8,r8,r9,0);
    m.spill(r8,-40);m.load(r8,bp,-24);m.spill(r8,-56);
    direct_tag(m);m.rr(0x09,r11,bx);m.spill(bx,-48);m.load(r8,bp,-40);
    m.byte(0x0f);m.mem(0x10,di,bp,-56,false);
    m.byte(0x41);m.byte(0x0f);m.byte(0x11);m.byte(0x78);m.byte(-16);
    m.load(ax,bp,-40);m.mark(4);m.pop(bx);m.leave();
    return m.finish();
}
bool record_body(Replay& m) {
    m.enter(32);m.byte(0x0f);m.mem(0x10,di,di,-16,false);
    m.byte(0x0f);m.mem(0x11,di,bp,-16,false);
    m.load(r8,bp,-16);m.load(r9,bp,-8);m.spill(r8,-32);m.spill(r9,-24);
    m.load(ax,bp,-32);m.load(dx,bp,-24);m.leave();
    return m.finish();
}
bool free_body(Replay& m,Roles& ids,uint32_t& record,uint32_t recycle) {
    m.enter(24);m.push(bx);m.mov(bx,di);m.test(bx);m.branch(equal,0);
    m.mov(di,bx);m.call(record);m.spill(ax,-16);m.spill(dx,-8);
    m.load(r8,bp,-8);direct_tag(m);m.rr(0x21,r11,r8);m.test(r8);m.branch(equal,1);
    m.load(di,bp,-16);m.call(ids.free,ids.release_address);m.branch(always,0);
    m.mark(1);m.load(di,bp,-16);m.mem(0x8d,si,bx,-16);m.call(recycle);
    m.mark(0);m.pop(bx);m.leave();
    return m.finish();
}

bool valid_table(const Unit& heap,const Roles& ids,const Image& image) {
    const auto& p=ids.placement;
    auto& syms=heap.o.symbols;
    if(ids.buckets>=syms.size()||ids.sizes>=syms.size())return false;
    for(uint32_t id:{ids.buckets,ids.sizes}) {
        auto& s=syms[id];
        if(!s.section||s.section>=heap.o.sections.size()||s.type!=SymbolType::Object||
           s.binding!=Binding::Local||s.alternate_entry||s.visibility!=Visibility::Default)return false;
        auto& sec=heap.o.sections[s.section];
        if(sec.group!=kNoGroup||sec.align!=16||s.value%8||s.size>sec.size||s.value>sec.size-s.size||
           sec.size>65536)return false;
        for(uint32_t k=1;k<syms.size();++k) {
            auto& q=syms[k];
            if(k!=id&&s.section==q.section&&(q.value>sec.size||q.size>sec.size-q.value||
               !disjoint(s.value,s.size,q.value,q.size)))return false;
        }
        if(id==ids.buckets) {
            // Record the exact kernel-visible state addresses. All 16
            // words are initially zero in the writable BSS tail.
            if(sec.kind!=SectionKind::Bss||!sec.bytes.empty()||s.value||s.size!=sec.size||
               s.size!=classes*bucket_bytes||p.buckets%16||
               p.buckets<image.data.address+image.data.files||
               s.size>image.data.memory||p.buckets-image.data.address>image.data.memory-s.size)
                return false;
        } else {
            if(sec.kind!=SectionKind::Rodata||s.size!=8*classes||p.sizes%8||
               sec.bytes.size()!=sec.size||!image.ro.covers(p.sizes,s.size))return false;
            for(uint64_t k=0;k<classes;++k)
                if(word(sec.bytes,s.value+8*k,8)!=slot_sizes[k]||
                   word(image.bytes,image.ro.file(p.sizes)+8*k,8)!=slot_sizes[k])return false;
        }
    }
    return true;
}
} // namespace

HeapSyncCheck check_native_heap_sync(const ObjectFile& heap,const ObjectFile& sync,
    const ObjectFile& host,const Bytes& image,const HeapSyncPlacements& p) {
    Image img{image};
    Unit h{heap,p.heap},s{sync,p.sync},a{host,p.host};
    if(!img.init()||!h.init(img)||!s.init(img)||!a.init(img))
        return {"unverified image or input shape"};
    if(!disjoint(p.heap,h.section().size,p.sync,s.section().size)||
       !disjoint(p.heap,h.section().size,p.host,a.section().size)||
       !disjoint(p.sync,s.section().size,p.host,a.section().size)||
       !host_placement(a,img))
        return {"inconsistent provider placement"};
    auto wait=s.named("cxcrt_wait32",false),wake=s.named("cxcrt_wake32",false);
    auto wait_import=h.named("cxcrt_wait32",true),wake_import=h.named("cxcrt_wake32",true);
    auto allocate=a.named("cxcrt_allocate",false),release=a.named("cxcrt_deallocate",false);
    Roles ids{p};
    ids.alloc=h.named("cxcrt_allocate",true);
    ids.free=h.named("cxcrt_deallocate",true);
    if(wait==none||wake==none||wait_import==none||wake_import==none||
       allocate==none||release==none||ids.alloc==none||ids.free==none)
        return {"ambiguous selected service"};
    ids.allocate_address=a.location(allocate);
    ids.release_address=a.location(release);
    ids.lock=h.caller(wait_import);ids.unlock=h.caller(wake_import);
    auto acquire=h.caller(ids.lock,ids.alloc),recycle=h.caller(ids.lock,ids.free);
    if(!h.local(ids.lock)||!h.local(ids.unlock)||!h.local(acquire)||!h.local(recycle)||
       ids.lock==ids.unlock||acquire==recycle)
        return {"missing local heap synchronization path"};
    for(auto& fix:h.section().relocations) {
        if(fix.symbol==ids.lock||fix.symbol==ids.unlock) {
            auto fn=h.owner(fix.offset);
            if(fn!=acquire&&fn!=recycle)return {"unexpected critical section"};
        }
    }
    HeapSyncCheck result;
    uint32_t kernel=none;
    Replay w{s,img,result,wait},n{s,img,result,wake};
    if(!wait_body(w,kernel)||!wake_body(n,kernel)||!s.local(kernel)||
       s.section().relocations.size()!=2)return {"futex syscall dispatch differs"};
    Replay k{s,img,result,kernel};
    if(!syscall_body(k))return {"kernel register assignment differs"};
    uint32_t map_kernel=none,extent=none,block=none;
    Replay map{a,img,result,allocate},unmap{a,img,result,release};
    if(!map_body(map,extent,map_kernel)||!unmap_body(unmap,block,map_kernel))
        return {"backing page or release ABI differs"};
    Replay extent_check{a,img,result,extent},block_read{a,img,result,block};
    Replay syscall{a,img,result,map_kernel};
    if(!extent_body(extent_check)||!block_body(block_read)||!syscall_body(syscall))
        return {"unchecked mapping extent, block or syscall"};
    Replay l{h,img,result,ids.lock},u{h,img,result,ids.unlock};
    if(!lock_body(l,wait_import,s.location(wait))||!unlock_body(u,wake_import,s.location(wake)))
        return {"atomic transition, retry or wake differs"};
    Replay enter{h,img,result,acquire},exit{h,img,result,recycle};
    if(!acquire_body(enter,ids))return {"acquire or failed allocation release differs"};
    if(!recycle_body(exit,ids))return {"recycle or retired page release differs"};
    auto malloc_entry=h.named("malloc",false),free_entry=h.named("free",false);
    auto aligned_entry=h.named("aligned_alloc",false);
    uint32_t allocator=none,record=none;
    Replay small{h,img,result,malloc_entry},aligned{h,img,result,aligned_entry},drop{h,img,result,free_entry};
    if(!malloc_body(small,allocator)||!aligned_body(aligned,allocator)||!free_body(drop,ids,record,recycle))
        return {"allocation or free entrypoint differs"};
    if(h.caller(acquire)!=allocator||h.caller(recycle)!=free_entry)
        return {"unexpected allocation owner"};
    Replay dispatch{h,img,result,allocator},read{h,img,result,record};
    if(!allocate_body(dispatch,ids,acquire)||!record_body(read))
        return {"dispatch bounds, direct tag or slot record differs"};
    if(!valid_table(h,ids,img))return {"unverified bucket storage or size table"};
    Replay page{h,img,result,ids.init},cap{h,img,result,ids.capacity};
    Replay add{h,img,result,ids.attach},del{h,img,result,ids.detach};
    if(!page_body(page)||!capacity_body(cap)||!attach_body(add)||!detach_body(del))
        return {"page construction or list management differs"};
    result.failure=nullptr;
    return result;
}
} // namespace native::link
