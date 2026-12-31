// SPDX-License-Identifier: Apache-2.0
#include "native/object/native_strict_machine.h"
#include "native/object/native_strict_parser_forward.h"
#include "gpu_compile/native_strict_parser_forward_lowir.hpp"
#include "native/object/native_strict_arithmetic.hpp"
#include "native/object/native_strict_allocation_machine.h"
#include "native/object/object_file.h"
#include "native/mir/registers.h"

#include <algorithm>
#include <bit>
#include <utility>
#include <unordered_map>
#include <unordered_set>

namespace native {
namespace {
using namespace object;
constexpr std::size_t kMaxEntries=1u<<20;
constexpr uint64_t kMaxBytes=64u<<20;
constexpr uint32_t kNone=UINT32_MAX;

bool fits(uint64_t offset,uint64_t size,uint64_t limit) {
    return offset<=limit && size<=limit-offset;
}
bool power_two(uint64_t n) {return n && !(n&(n-1));}
uint64_t entry_key(uint32_t section,uint64_t offset) {
    // The aggregate byte budget is much smaller than UINT32_MAX.
    return (uint64_t(section)<<32)|offset;
}
unsigned relocation_width(uint32_t type) {
    switch(type) {
    case R_X86_64_64:case R_X86_64_PC64:case R_X86_64_GOTOFF64:case R_X86_64_GOTPC64:return 8;
    case R_X86_64_PC32:case R_X86_64_PLT32:case R_X86_64_GOTPCREL:
    case R_X86_64_32:case R_X86_64_32S:case R_X86_64_GOTTPOFF:
    case R_X86_64_TPOFF32:case R_X86_64_GOTPC32:case R_X86_64_GOTPCRELX:
    case R_X86_64_REX_GOTPCRELX:return 4;
    case R_X86_64_16:case R_X86_64_PC16:return 2;
    case R_X86_64_8:case R_X86_64_PC8:return 1;
    default:return 0;
    }
}

// The exact inert padding forms the x64 assembler itself emits. Recognize
// multibyte NOPs only in these forms; no arbitrary segment-prefix or
// memory operation is a padding instruction.
unsigned nop_size(const std::vector<uint8_t>& bytes,uint64_t at,uint64_t end) {
    static constexpr uint8_t nops[][10]={
        {0x90},
        {0x66,0x90},
        {0x0f,0x1f,0x00},
        {0x0f,0x1f,0x40,0x00},
        {0x0f,0x1f,0x44,0x00,0x00},
        {0x66,0x0f,0x1f,0x44,0x00,0x00},
        {0x0f,0x1f,0x80,0x00,0x00,0x00,0x00},
        {0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00},
        {0x66,0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00},
        {0x66,0x2e,0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00}
    };
    if(at>=end)return 0;
    const auto first=bytes[at];
    if(first!=0x90 && first!=0x66 && first!=0x0f)return 0;
    for(unsigned len=10;len>0;--len)
        if(fits(at,len,end) && std::equal(nops[len-1],nops[len-1]+len,bytes.begin()+at))
            return len;
    return 0;
}

enum class Transfer : uint8_t { None,Conditional,Jump,Call,Return };
struct Decoded {
    uint64_t next=0, displacement=0;
    unsigned displacement_width=0;
    int64_t relative=0;
    Transfer transfer=Transfer::None;
};

// This decoder is for the closed scalar machine shape of Native Strict,
// not a general x86 emulator. It reads actual emitted bytes, proves every
// instruction has one complete supported encoding in the owning range,
// and returns direct control fields for independent target validation.
class Decoder {
    const std::vector<uint8_t>& bytes_;
    const uint64_t start_,end_;
    uint64_t at_;
    bool operand16_=false,rex_present_=false;
    const bool division_;
    uint8_t rex_=0;
    bool take(uint8_t& value) {
        if(at_>=end_ || at_-start_>=15)return false;
        value=bytes_[at_++];return true;
    }
    bool skip(unsigned count) {
        if(!fits(at_,count,end_) || count>15-(at_-start_))return false;
        at_+=count;return true;
    }
    bool rex_w() const {return (rex_&8)!=0;}
    bool no_prefix() const {return !operand16_&&!rex_present_;}
    unsigned immediate_width() const {return operand16_ ? 2 : 4;}
    bool data_width(bool byte) const {
        // The producer uses canonical scalar width prefixes. A REX low
        // byte register selector is allowed, but never REX.W / 66 on byte.
        return byte ? !operand16_&&!rex_w() : !(operand16_&&rex_w());
    }
    struct RM {uint8_t mod=0,reg=0,rm=0;};
    bool modrm(RM& m,bool memory_only=false) {
        uint8_t raw=0;if(!take(raw))return false;
        m={uint8_t(raw>>6),uint8_t((raw>>3)&7),uint8_t(raw&7)};
        if(m.mod==3)return !memory_only;
        // No absolute or RIP-relative memory in this initial closed source
        // scope: actual frame/owner addresses have a register base. Calls
        // have their own PC-relative relocation contract.
        if(m.mod==0 && m.rm==5)return false;
        if(m.rm==4) {
            uint8_t sib=0;if(!take(sib))return false;
            const unsigned index=(sib>>3)&7,base=sib&7,scale=sib>>6;
            if(m.mod==0 && base==5)return false; // no owned base
            if(index==4 && !(rex_&2) && scale!=0)return false; // no index, noncanonical scale
        }
        return m.mod==1 ? skip(1) : m.mod==2 ? skip(4) : true;
    }
    bool binary(bool byte,bool memory_only=false) {
        RM m;return data_width(byte)&&modrm(m,memory_only);
    }
    bool group(RM& m,bool byte) {
        return data_width(byte) && !(rex_&4) && modrm(m);
    }
    bool relative(Decoded& d,Transfer transfer,unsigned n) {
        if(!no_prefix() || !fits(at_,n,end_))return false;
        d.transfer=transfer;d.displacement=at_;d.displacement_width=n;
        uint64_t v=0;
        for(unsigned i=0;i<n;++i) {uint8_t b=0;if(!take(b))return false;v|=uint64_t(b)<<(8*i);}
        const uint64_t sign=uint64_t(1)<<(8*n-1);
        d.relative=(v&sign) ? int64_t(v)-int64_t(sign*2) : int64_t(v);
        return true;
    }
    bool decode_body(Decoded& d,uint8_t op) {
        // GPR push/pop. All physical register identities are encoded by
        // the low 3 bits and optional REX.B; other prefix bits are not a
        // current-producer encoding of this instruction.
        if(op>=0x50 && op<=0x5f)return !operand16_ && !(rex_&0x0e);
        if(op>=0xb0 && op<=0xb7)return data_width(true) && !(rex_&6) && skip(1);
        if(op>=0xb8 && op<=0xbf)return data_width(false) && !(rex_&6) && skip(rex_w()?8:immediate_width());
        if(op>=0x70 && op<=0x7f)return relative(d,Transfer::Conditional,1);
        // x86 integer ALU register/memory forms and accumulator immediates.
        if(op<0x40 && (op&7)<=5) {
            const unsigned form=op&7;
            if(form<=3)return binary((form&1)==0);
            return data_width(form==4) && !(rex_&7) && skip(form==4?1:immediate_width());
        }
        RM m;
        switch(op) {
        case 0x63: // movsxd: the actual 64-bit extension selected by Native
            return rex_w() && !operand16_ && modrm(m);
        case 0x69:case 0x6b:
            return binary(false)&&skip(op==0x69?immediate_width():1);
        case 0x80:case 0x81:case 0x83:
            return group(m,op==0x80)&&skip(op==0x81?immediate_width():1);
        case 0x84:case 0x88:case 0x8a:return binary(true);
        case 0x85:case 0x89:case 0x8b:return binary(false);
        case 0x8d:return !operand16_ && binary(false,true);
        case 0xa8:return data_width(true)&&!(rex_&7)&&skip(1);
        case 0xa9:return data_width(false)&&!(rex_&7)&&skip(immediate_width());
        case 0xc0:case 0xc1:case 0xd0:case 0xd1:case 0xd2:case 0xd3:
            // Defined shift/rotate group encodings; invalid extension 6
            // rejected. Source-level arithmetic proof remains independent.
            return group(m,op==0xc0||op==0xd0||op==0xd2)&&m.reg!=6 &&
                ((op==0xc0||op==0xc1)?skip(1):true);
        case 0xc6:case 0xc7:
            return group(m,op==0xc6)&&m.reg==0 && skip(op==0xc6?1:immediate_width());
        case 0x99:return division_&&!operand16_&&(!rex_present_||rex_==0x48); // actual cdq/cqo
        case 0xc3:
            if(!no_prefix())return false;
            d.transfer=Transfer::Return;return true;
        case 0xc9:return no_prefix(); // leave
        case 0xe8:return relative(d,Transfer::Call,4);
        case 0xe9:return relative(d,Transfer::Jump,4);
        case 0xeb:return relative(d,Transfer::Jump,1);
        case 0xf6:case 0xf7:
            if(!group(m,op==0xf6))return false;
            // test, not, neg are the closed scalar forms. The other
            // multiply/divide groups are not current supported machine shape.
            return m.reg==0 ? skip(op==0xf6?1:immediate_width()) :
                m.reg==2||m.reg==3||(division_&&op==0xf7&&!operand16_&&(m.reg==6||m.reg==7));
        case 0xfe:return group(m,true)&&m.reg<=1;
        case 0xff:
            // Inc/dec and ordinary register/memory push only; explicitly
            // no indirect call, jump or far transfer.
            return group(m,false)&&(m.reg<=1||(m.reg==6&&!operand16_&&!rex_w()));
        case 0x0f:{
            uint8_t second=0;if(!take(second))return false;
            if(second>=0x80&&second<=0x8f)return relative(d,Transfer::Conditional,4);
            if(second>=0x40&&second<=0x4f)return binary(false); // cmovcc
            if(second>=0x90&&second<=0x9f)return group(m,true)&&m.reg==0;
            if(second==0xb6||second==0xb7||second==0xbe||second==0xbf||second==0xaf)
                return binary(false);
            return false;
        }
        default:return false;
        }
    }
public:
    Decoder(const std::vector<uint8_t>& bytes,uint64_t start,uint64_t end,bool div):bytes_(bytes),start_(start),end_(end),at_(start),division_(div){}
    bool run(Decoded& d) {
        if(const auto n=nop_size(bytes_,start_,end_)) {
            d.next=start_+n;return true;
        }
        uint8_t op=0;if(!take(op))return false;
        if(op==0x66) {operand16_=true;if(!take(op))return false;}
        if(op>=0x40&&op<=0x4f) {rex_present_=true;rex_=op;if(!take(op))return false;}
        if(!decode_body(d,op))return false;
        d.next=at_;return true;
    }
};

// Read the fixed-frame addressing actually emitted for the two INTEGER
// eightbytes. Only the paired frame copy below admits MOVUPS. No general
// vector, free-standing XMM access or arbitrary indexed address is added.
using PairKind=NativeStrictPairKind;
struct PairFrame {
    const std::vector<uint8_t>& bytes;
    uint64_t end,body;
    bool rbp=false,red_zone=false;
    int32_t bias=0;
    uint32_t reserve=0;

    bool take(uint64_t& at,uint8_t byte) const {
        if(at>=end||bytes[at]!=byte)return false;
        ++at;return true;
    }
    bool word(uint64_t& at,uint32_t value) const {
        for(unsigned i=0;i<4;++i)
            if(!take(at,static_cast<uint8_t>(value>>(8*i))))return false;
        return true;
    }
    bool adjust(uint64_t& at,uint8_t op) const {
        const bool small=reserve<=127;
        return take(at,0x48)&&take(at,small?0x83:0x81)&&take(at,op)&&
            (small?take(at,static_cast<uint8_t>(reserve)):word(at,reserve));
    }
    bool prologue(uint32_t stack,bool leaf) {
        if(!stack||stack%16||stack>(1u<<20))return false;
        rbp=take(body,0x55);
        if(rbp&&(!take(body,0x48)||!take(body,0x89)||!take(body,0xe5)))return false;
        reserve=stack+(rbp?0:8);
        auto at=body;
        if(adjust(at,0xec)) {
            body=at;
            bias=rbp?0:static_cast<int32_t>(stack);
            return true;
        }
        if(rbp||!leaf||stack>120)return false;
        red_zone=true;bias=-8;return true;
    }
    bool epilogue(uint64_t at) const {
        if(rbp) {
            if(!take(at,0xc9))return false;
        } else if(!red_zone&&!adjust(at,0xc4))return false;
        return take(at,0xc3)&&at==end;
    }
    bool address(uint64_t& at,uint8_t reg,int32_t home) const {
        const int32_t disp=home+bias;
        const unsigned mode=!rbp&&!disp?0:disp>=-128&&disp<=127?1:2;
        const unsigned modrm=(mode<<6)|((reg&7)<<3)|(rbp?5:4);
        if(!take(at,static_cast<uint8_t>(modrm))||(!rbp&&!take(at,0x24)))return false;
        return !mode||(mode==1?take(at,static_cast<uint8_t>(disp)):word(at,static_cast<uint32_t>(disp)));
    }
    bool move(uint64_t& at,const NativeStrictPairAccess& access) const {
        if(access.kind==PairKind::Copy)
            return take(at,0x0f)&&take(at,0x10)&&address(at,7,access.home)&&
                   take(at,0x0f)&&take(at,0x11)&&address(at,7,access.destination);
        const bool load=access.kind==PairKind::Argument||access.kind==PairKind::Return;
        for(unsigned i=0;i<2;++i) {
            const auto reg=i?access.second:access.first;
            if(!take(at,reg>=8?0x4c:0x48)||!take(at,load?0x8b:0x89)||
               !address(at,reg,access.home+(i?8:0)))return false;
        }
        return true;
    }
};

#include "native/object/native_strict_arithmetic_machine.inc"
#include "native/object/native_strict_parser_machine.inc"

class Validator {
    const ObjectFile& object_;
    const std::vector<MachineFunctionRange>& ranges_;
    const std::unordered_set<uint32_t>* division_symbols_;
    NativeStrictMachineResult out_;
    const std::vector<NativeStrictTlsMachineAccess>* tls_;
    const NativeAllocationMachineIdentity* allocation_;
    bool allocation_seen_=false;
    std::unordered_map<uint64_t,NativeStrictTlsMachineAccess> tls_remaining_;
    std::vector<std::vector<const MachineFunctionRange*>> by_section_;
    std::vector<std::vector<const Relocation*>> relocs_;
    std::unordered_map<uint64_t,const MachineFunctionRange*> entries_;
    std::unordered_map<uint32_t,const MachineFunctionRange*> symbols_;
    bool reject(const char* message,uint32_t symbol=kNone,uint64_t offset=0) {
        out_.unsupported=message;out_.object_symbol=symbol;out_.offset=offset;return false;
    }
    bool check_object() {
        if(object_.architecture!=target_model::Architecture::X86_64 ||
           object_.assembly_text || !object_.assembly_fragments.empty())
            return reject("unsupported native Strict machine target or assembly shape");
        if(object_.sections.empty()||object_.symbols.empty()||object_.strings.empty()||
           object_.strings.front()!='\0'||object_.strings.back()!='\0'||
           object_.strings.size()>kMaxBytes||object_.sections.size()>kMaxEntries||
           object_.symbols.size()>kMaxEntries||object_.groups.size()>kMaxEntries||
           ranges_.empty()||ranges_.size()>kMaxEntries)
            return reject("native machine object resource or null table boundary");
        if(object_.sections[0].kind!=SectionKind::Null||object_.sections[0].size||
           !object_.sections[0].bytes.empty()||!object_.sections[0].relocations.empty()||
           object_.symbols[0].section!=kUndefinedSection||
           object_.symbols[0].name||object_.symbols[0].value||object_.symbols[0].size)
            return reject("native machine object invalid null entry");
        by_section_.resize(object_.sections.size());relocs_.resize(object_.sections.size());
        uint64_t remaining=kMaxBytes;std::size_t reloc_remaining=kMaxEntries;
        for(uint32_t i=1;i<object_.sections.size();++i) {
            const auto& sec=object_.sections[i];++out_.section_checks;
            const bool zerofill=sec.kind==SectionKind::Bss||sec.kind==SectionKind::TlsBss;
            if(sec.kind==SectionKind::Null||unsigned(sec.kind)>unsigned(SectionKind::MetadataStrings)||
               sec.name>=object_.strings.size()||!power_two(sec.align)||sec.align>kMaxBytes||
               sec.size>remaining|| (zerofill ? !sec.bytes.empty() : sec.size!=sec.bytes.size())||
               (sec.group!=kNoGroup&&sec.group>=object_.groups.size())||
               sec.relocations.size()>reloc_remaining||(zerofill&&!sec.relocations.empty()))
                return reject("native machine object section bounds or resource limit");
            remaining-=sec.size;reloc_remaining-=sec.relocations.size();
            auto& ordered=relocs_[i];ordered.reserve(sec.relocations.size());
            for(const auto& reloc:sec.relocations)ordered.push_back(&reloc);
            std::sort(ordered.begin(),ordered.end(),[](auto* a,auto* b){return a->offset<b->offset;});
            uint64_t prior_end=0;
            for(const auto* reloc:ordered) {
                ++out_.relocation_checks;
                const auto width=relocation_width(reloc->type);
                if(!width||!reloc->symbol||reloc->symbol>=object_.symbols.size()||
                   reloc->offset<prior_end||!fits(reloc->offset,width,sec.bytes.size()))
                    return reject("native machine relocation bounds, type or overlap",reloc->symbol,reloc->offset);
                if((reloc->type==R_X86_64_TPOFF32||reloc->type==R_X86_64_GOTTPOFF)&&sec.kind!=SectionKind::Text)
                    return reject("TLS relocation outside checked code",reloc->symbol,reloc->offset);
                prior_end=reloc->offset+width;
            }
        }
        for(uint32_t i=1;i<object_.symbols.size();++i) {
            const auto& symbol=object_.symbols[i];++out_.symbol_checks;
            if(symbol.name>=object_.strings.size()||unsigned(symbol.binding)>unsigned(Binding::Weak)||
               unsigned(symbol.type)>unsigned(SymbolType::Tls)||unsigned(symbol.visibility)>unsigned(Visibility::Protected))
                return reject("native machine symbol encoding or name bounds",i);
            if(symbol.section==kUndefinedSection||symbol.section==kAbsoluteSection||symbol.section==kCommonSection)continue;
            if(symbol.section>=object_.sections.size()||!fits(symbol.value,symbol.size,object_.sections[symbol.section].size))
                return reject("native machine symbol outside owned section",i,symbol.value);
        }
        std::size_t group_remaining=kMaxEntries;
        for(const auto& group:object_.groups) {
            if(!group.signature||group.signature>=object_.symbols.size()||group.sections.size()>group_remaining)
                return reject("native machine object group bounds");
            group_remaining-=group.sections.size();
            for(auto section:group.sections)if(!section||section>=object_.sections.size())
                return reject("native machine object group member bounds");
        }
        return true;
    }
    bool check_ranges() {
        std::unordered_set<uint32_t> lowir;
        // A structural-only observation has no MIR ownership at all. Never
        // accept a mixture of structural ranges and bound Strict ranges.
        const bool bound=ranges_.front().transfers.owner!=kNone;
        const bool arithmetic=bool(ranges_.front().transfers.arithmetic);
        if(arithmetic&&(!bound||allocation_||ranges_.size()>256||(tls_&&!tls_->empty())))
            return reject("invalid arithmetic machine ownership");
        std::unordered_set<std::string> arithmetic_names;
        std::size_t division_owners=0;
        std::size_t remaining=kMaxEntries;
        for(const auto& r:ranges_) {
            const auto& plan=r.transfers;
            if(arithmetic!=bool(plan.arithmetic))
                return reject("incomplete arithmetic machine ownership",r.object_symbol,r.offset);
            if(plan.owner!=(bound?r.lowir_symbol:kNone)||(!bound&&!plan.calls.empty())||
               plan.calls.size()>remaining)
                return reject("native machine MIR transfer plan ownership or budget",r.object_symbol,r.offset);
            remaining-=plan.calls.size();
            if(plan.pairs.empty()!=(plan.frame_bytes==0)||plan.pairs.size()>remaining||
               (!plan.pairs.empty()&&(!bound||plan.frame_bytes>(1u<<20)||
                                     (allocation_&&r.lowir_symbol==allocation_->range.lowir_symbol))))
                return reject("native machine pair ownership or budget",r.object_symbol,r.offset);
            remaining-=plan.pairs.size();
            for(std::size_t i=0;i<plan.pairs.size();++i) {
                const auto& a=plan.pairs[i];
                const auto home=[&](int32_t pos) {
                    return pos<=-16&&pos%8==0&&int64_t(pos)>=-int64_t(plan.frame_bytes);
                };
                if(a.instruction>=kMaxEntries||!home(a.home)||
                   (i&&a.instruction<=plan.pairs[i-1].instruction))
                    return reject("native machine pair frame or order",r.object_symbol,r.offset);
                if(a.kind==PairKind::Copy) {
                    const auto delta=int64_t(a.home)-a.destination;
                    if(!home(a.destination)||(delta>-16&&delta<16))
                        return reject("native machine pair copy overlap or extent",r.object_symbol,r.offset);
                } else if(a.kind==PairKind::Return||a.kind==PairKind::Result) {
                    if(a.first!=mir_model::RAX||a.second!=mir_model::RDX)
                        return reject("native machine pair result register identity",r.object_symbol,r.offset);
                } else {
                    const auto& regs=mir_model::kArgGprs;
                    bool integer=false;
                    for(unsigned j=0;j<5;++j)if(a.first==regs[j]&&a.second==regs[j+1])integer=true;
                    if(!integer||(a.kind!=PairKind::Argument&&a.kind!=PairKind::Entry))
                        return reject("native machine pair argument register identity",r.object_symbol,r.offset);
                }
            }
            for(std::size_t i=0;i<plan.calls.size();++i) {
                const auto& site=plan.calls[i];
                if(site.instruction==kNone||site.target==kNone||!site.object_symbol||
                   site.object_symbol>=object_.symbols.size()||
                   (i&&site.instruction<=plan.calls[i-1].instruction))
                    return reject("native machine final MIR transfer site or order",r.object_symbol,r.offset);
            }
            if(r.lowir_symbol==kNone||!r.object_symbol||r.object_symbol>=object_.symbols.size()||
               !r.section||r.section>=object_.sections.size()||
               object_.sections[r.section].kind!=SectionKind::Text||!r.size||
               !fits(r.offset,r.size,object_.sections[r.section].size)||
               !lowir.insert(r.lowir_symbol).second||!symbols_.emplace(r.object_symbol,&r).second||
               !entries_.emplace(entry_key(r.section,r.offset),&r).second)
                return reject("native machine function ownership/range coverage mismatch",r.object_symbol,r.offset);
            const auto& s=object_.symbols[r.object_symbol];
            if(s.type!=SymbolType::Function||s.section!=r.section||s.value!=r.offset||s.size!=r.size)
                return reject("native machine function symbol does not own emitted range",r.object_symbol,r.offset);
            if(arithmetic) {
                const auto& p=*plan.arithmetic;
                const auto divides=p.identity.divisions!=0;
                if(p.identity.symbol!=r.lowir_symbol||p.name.empty()||!arithmetic_names.insert(p.name).second||
                   p.name!=object_.symbol_name(r.object_symbol)||s.binding!=(p.local?Binding::Local:p.weak?Binding::Weak:Binding::Global)||
                   s.visibility!=Visibility::Default||
                   divides!=bool(division_symbols_&&division_symbols_->count(r.lowir_symbol)))
                    return reject("arithmetic physical symbol or division owner mismatch",r.object_symbol,r.offset);
                if(p.identity.role>=NativeStrictArithmeticRole::ByteScalar) {
                    const auto& code=object_.sections[r.section];
                    if(p.weak) {
                        if(code.group>=object_.groups.size()||p.local||r.offset||code.size!=r.size||
                           object_.groups[code.group].signature!=r.object_symbol||
                           object_.groups[code.group].sections.size()!=1||
                           object_.groups[code.group].sections.front()!=r.section)
                            return reject("weak byte unit lacks its own section group",r.object_symbol,r.offset);
                    } else if(code.group!=kNoGroup)
                        return reject("unexpected byte unit code group",r.object_symbol,r.offset);
                } else if(p.weak||!p.addresses.empty())
                    return reject("arithmetic function acquired foreign address authority",r.object_symbol,r.offset);
                division_owners+=divides;
            }
            by_section_[r.section].push_back(&r);
        }
        if(arithmetic&&division_symbols_&&division_owners!=division_symbols_->size())
            return reject("extra arithmetic division owner");
        for(uint32_t i=1;i<object_.symbols.size();++i) {
            const auto& s=object_.symbols[i];
            if(arithmetic&&s.type==SymbolType::Function&&!symbols_.count(i))
                return reject("arithmetic function alias or missing owner",i,s.value);
            if(s.type!=SymbolType::Function||s.section==kUndefinedSection||s.section==kAbsoluteSection||s.section==kCommonSection)continue;
            // A defined alias may name the exact same complete code region;
            // no hidden executable object/function bytes are admitted.
            auto entry=entries_.find(entry_key(s.section,s.value));
            if(entry==entries_.end()||entry->second->size!=s.size)
                return reject("native machine defined function lacks emitted range",i,s.value);
        }
        for(auto& list:by_section_) {
            std::sort(list.begin(),list.end(),[](auto* a,auto* b){return a->offset<b->offset;});
            uint64_t prior_end=0;
            for(auto* r:list) {
                if(r->offset<prior_end)return reject("native machine overlapping emitted functions",r->object_symbol,r->offset);
                prior_end=r->offset+r->size;
            }
        }
        return true;
    }
    bool pad(const Section& section,uint64_t at,uint64_t end) {
        while(at<end) {
            if(section.bytes[at]==0xcc) {++at;continue;}
            const auto n=nop_size(section.bytes,at,end);
            if(!n)return reject("native machine unowned executable bytes",kNone,at);
            at+=n;
        }
        return true;
    }
    bool relocation_target(const Relocation& reloc) {
        if(reloc.type!=R_X86_64_PC32&&reloc.type!=R_X86_64_PLT32)return false;
        const auto& target=object_.symbols[reloc.symbol];
        if(!target.section||target.section>=object_.sections.size()||
           object_.sections[target.section].kind!=SectionKind::Text)return false;
        // The actual x86 rel32 field is based four bytes before the next
        // instruction. The common direct function reloc owns exactly -4.
        // A section symbol plus offset can also identify an actual entry.
        if(target.type==SymbolType::Function)
            return reloc.addend==-4&&entries_.count(entry_key(target.section,target.value))!=0;
        if(target.type!=SymbolType::Section||reloc.addend< -4 ||
           reloc.addend>int64_t(kMaxBytes))return false;
        const uint64_t delta=uint64_t(reloc.addend+4);
        return fits(target.value,delta,object_.sections[target.section].size)&&
            entries_.count(entry_key(target.section,target.value+delta))!=0;
    }
    // Exact emitted local-exec address materialization, immediately consumed by
    // one full-width scalar access. No general FS addressing or indirect
    // address is accepted. Relocation identifies the in-memory proved region.
    uint64_t tls_sequence(const Section& sec,const MachineFunctionRange& range,uint64_t at,uint64_t end,
                          const std::vector<const Relocation*>& relocs,std::size_t& ri) {
        static constexpr uint8_t prefix[]={0x64,0x4c,0x8b,0x14,0x25,0,0,0,0,0x49,0x81,0xc2,0,0,0,0};
        if(!tls_||end-at<19||!std::equal(std::begin(prefix),std::end(prefix),sec.bytes.begin()+at)||
           ri>=relocs.size())return 0;
        const auto& reloc=*relocs[ri];
        if(reloc.offset!=at+12||reloc.type!=R_X86_64_TPOFF32||reloc.addend!=0)return 0;
        const auto it=tls_remaining_.find((uint64_t(range.lowir_symbol)<<32)|reloc.symbol);
        if(it==tls_remaining_.end())return 0;
        auto& use=it->second;
        const auto p=sec.bytes[at+16],op=sec.bytes[at+17],modrm=sec.bytes[at+18];
        const bool direct=(modrm&0xc7)==2;
        // The actual selector also folds a typed 32-bit load feeding a
        // comparison into CMP r/m32, imm8 or imm32. Only the exact /7 group with
        // r10 as base and no displacement is a read, never the other
        // ALU group members that modify memory. Count it against the
        // checked source/LowIR read identity, not the write allowance.
        const bool cmp8=p==0x41&&op==0x83&&modrm==0x3a&&end-at>=20;
        const bool cmp32=p==0x41&&op==0x81&&modrm==0x3a&&end-at>=23;
        const bool read=cmp8||cmp32||(direct&&(use.unsigned_value?((p==0x41||p==0x45)&&op==0x8b):((p==0x49||p==0x4d)&&op==0x63)));
        const bool write=direct&&(p==0x41||p==0x45)&&op==0x89;
        const bool immediate=p==0x41&&op==0xc7&&modrm==2&&end-at>=23;
        if(!read&&!write&&!immediate)return 0;
        const auto next=at+(immediate||cmp32?23:cmp8?20:19);
        if(ri+1<relocs.size()&&relocs[ri+1]->offset<next)return 0;
        auto& remaining=read?use.reads:use.writes;
        if(!remaining)return 0;
        --remaining;++ri;++out_.tls_relocation_checks;
        out_.instructions+=3;out_.code_bytes+=next-at;
        return next;
    }
    bool function(const Section& sec,const MachineFunctionRange& range,
                  const std::vector<const Relocation*>& relocs,std::size_t& ri) {
        if(range.transfers.arithmetic) {
            ArithmeticReadback readback(range,sec,relocs,ri,symbols_,out_,object_);
            return readback.run()||reject("arithmetic machine differs from checked final MIR",
                                          range.object_symbol,readback.offset());
        }
        const uint64_t end=range.offset+range.size;
        const bool bound=range.transfers.owner!=kNone;
        const auto& calls=range.transfers.calls;
        if(allocation_&&range.lowir_symbol==allocation_->range.lowir_symbol) {
            const auto& expected=allocation_->range;
            if(allocation_seen_||range.object_symbol!=expected.object_symbol||range.section!=expected.section||
               range.offset!=expected.offset||range.size!=expected.size)
                return reject("provisional allocation machine range identity differs",range.object_symbol,range.offset);
            const auto checked=check_native_allocation_machine(object_,*allocation_);
            if(!checked.covered())return reject(checked.unsupported.c_str(),range.object_symbol,range.offset);
            std::size_t count=0;
            while(ri<relocs.size()&&relocs[ri]->offset<end){++ri;++count;}
            if(count!=checked.relocations)
                return reject("provisional allocation relocations differ from owned range",range.object_symbol,range.offset);
            if(bound) {
                // The exact provider validator above already checks both
                // concrete instruction fields and the malloc/free symbols.
                if(calls.size()!=2||calls[0].tail||calls[1].tail||calls[0].target==calls[1].target||
                   calls[0].object_symbol!=allocation_->allocation_symbol||
                   calls[1].object_symbol!=allocation_->release_symbol)
                    return reject("provisional allocation final MIR transfers differ",range.object_symbol,range.offset);
                out_.direct_transfer_checks+=2;
                ++out_.transfer_plan_checks;
            }
            allocation_seen_=true;
            out_.instructions+=checked.instructions;out_.code_bytes+=checked.bytes;
            out_.branch_checks+=checked.branches;++out_.functions;return true;
        }
        std::vector<uint8_t> starts(static_cast<std::size_t>(range.size),0);
        std::vector<uint64_t> local_targets;
        Transfer final=Transfer::None;
        std::size_t next_call=0,next_pair=0;
        const auto& pairs=range.transfers.pairs;
        PairFrame frame{sec.bytes,end,range.offset};
        if(!pairs.empty()&&!frame.prologue(range.transfers.frame_bytes,calls.empty()))
            return reject("native machine pair frame prologue differs",range.object_symbol,range.offset);
        uint64_t entry=frame.body,result_at=end,argument_end=end;
        bool pending_argument=false,returned_pair=false;
        for(uint64_t at=range.offset;at<end;) {
            starts[at-range.offset]=1;
            if(next_pair<pairs.size()) {
                const auto& op=pairs[next_pair];
                const bool before_call=next_call==calls.size()||op.instruction<calls[next_call].instruction;
                auto next=at;
                if(before_call&&frame.move(next,op)) {
                    if(ri<relocs.size()&&relocs[ri]->offset<next)
                        return reject("native machine relocation in two-INTEGER transfer",range.object_symbol,at);
                    if(op.kind==PairKind::Entry) {
                        if(at!=entry)return reject("native machine pair entry misplaced",range.object_symbol,at);
                        entry=next;++out_.pair_entries;
                    } else if(op.kind==PairKind::Argument) {
                        if(next_call==calls.size()||(pending_argument&&argument_end!=at))
                            return reject("native machine pair arguments misplaced",range.object_symbol,at);
                        pending_argument=true;argument_end=next;++out_.pair_arguments;
                    } else if(op.kind==PairKind::Result) {
                        if(at!=result_at)return reject("native machine pair result misplaced",range.object_symbol,at);
                        result_at=end;++out_.pair_results;
                    } else if(op.kind==PairKind::Return) {
                        if(!frame.epilogue(next))
                            return reject("native machine pair return lacks exact epilogue",range.object_symbol,at);
                        returned_pair=true;++out_.pair_returns;
                    } else ++out_.pair_copies;
                    // A pair has one admissible entry. Do not make its upper
                    // word or the second half of MOVUPS a branch destination.
                    ++next_pair;out_.instructions+=2;out_.code_bytes+=next-at;
                    final=Transfer::None;at=next;continue;
                }
            }
            if(const auto next=tls_sequence(sec,range,at,end,relocs,ri)) {at=next;final=Transfer::None;continue;}
            Decoded decoded;
            if(!Decoder(sec.bytes,at,end,division_symbols_&&division_symbols_->count(range.lowir_symbol)).run(decoded))
                return reject("unsupported or truncated native scalar machine instruction",range.object_symbol,at);
            if(ri<relocs.size()&&relocs[ri]->offset<decoded.next) {
                const auto& reloc=*relocs[ri];
                if((decoded.transfer!=Transfer::Call&&decoded.transfer!=Transfer::Jump)||
                   decoded.displacement_width!=4||reloc.offset!=decoded.displacement||
                   !relocation_target(reloc)||decoded.relative!=0)
                    return reject("native machine relocation not a closed direct transfer field",range.object_symbol,reloc.offset);
                if(bound) {
                    // The object writer emits a PLT32 fixup naming the exact
                    // function, even for a local call. Address-equivalent
                    // aliases and section-relative substitutes are not proof.
                    const auto owner=symbols_.find(reloc.symbol);
                    if(next_call==calls.size()||owner==symbols_.end()||reloc.type!=R_X86_64_PLT32||
                       calls[next_call].target!=owner->second->lowir_symbol||
                       calls[next_call].object_symbol!=reloc.symbol||
                       calls[next_call].tail!=(decoded.transfer==Transfer::Jump))
                        return reject("native machine direct transfer differs from final MIR",range.object_symbol,at);
                    if((next_pair<pairs.size()&&pairs[next_pair].instruction<=calls[next_call].instruction)||
                       (pending_argument&&argument_end!=at))
                        return reject("native machine missing two-INTEGER call transfer",range.object_symbol,at);
                    pending_argument=false;result_at=decoded.next;++next_call;
                }
                ++ri;++out_.branch_checks;
                if(ri<relocs.size()&&relocs[ri]->offset<decoded.next)
                    return reject("native machine multiple relocation sites in instruction",range.object_symbol,relocs[ri]->offset);
            } else if(decoded.displacement_width) {
                // The section resource bound keeps this signed arithmetic
                // far inside int64 and allows a genuine backwards target.
                const int64_t target=int64_t(decoded.next)+decoded.relative;
                if(target<0 || uint64_t(target)>=sec.size)
                    return reject("native machine branch leaves executable section",range.object_symbol,at);
                const auto to=uint64_t(target);
                if(bound&&(decoded.transfer==Transfer::Call||to<range.offset||to>=end))
                    return reject("native machine nonlocal transfer lacks MIR relocation",range.object_symbol,at);
                if(decoded.transfer==Transfer::Call) {
                    if(!entries_.count(entry_key(range.section,to)))
                        return reject("native machine call target lacks owned function entry",range.object_symbol,at);
                } else if(to>=range.offset&&to<end)
                    local_targets.push_back(to);
                else if(decoded.transfer!=Transfer::Jump||!entries_.count(entry_key(range.section,to)))
                    return reject("native machine branch leaves owned function range",range.object_symbol,at);
                ++out_.branch_checks;
            }
            final=decoded.transfer;++out_.instructions;out_.code_bytes+=decoded.next-at;
            at=decoded.next;
        }
        if(next_pair!=pairs.size()||pending_argument||(returned_pair&&final!=Transfer::Return))
            return reject("native machine missing two-INTEGER pair transfer",range.object_symbol,end);
        if(next_call!=calls.size())
            return reject("native machine missing final MIR direct transfer",range.object_symbol,end);
        for(auto target:local_targets)if(!starts[target-range.offset])
            return reject("native machine branch target not an instruction boundary",range.object_symbol,target);
        if(final!=Transfer::Return&&final!=Transfer::Jump)
            return reject("native machine function can fall through its owned range",range.object_symbol,end);
        if(bound) {
            out_.direct_transfer_checks+=next_call;
            ++out_.transfer_plan_checks;
        }
        ++out_.functions;return true;
    }
public:
    Validator(const ObjectFile& obj,const std::vector<MachineFunctionRange>& ranges,const std::unordered_set<uint32_t>* div,const std::vector<NativeStrictTlsMachineAccess>* tls,const NativeAllocationMachineIdentity* allocation)
        :object_(obj),ranges_(ranges),division_symbols_(div),tls_(tls),allocation_(allocation){}
#include "native/object/native_strict_parser_forward_machine.inc"
    NativeStrictMachineResult run(const NativeStrictParserMachinePlan* parser=nullptr) {
        if(!check_object()||!check_ranges())return std::move(out_);
        if(parser&&(tls_||division_symbols_||allocation_||!parser_roles(object_,ranges_,*parser))) {
            reject("invalid native parser machine roles or identities");return std::move(out_);
        }
        if(tls_)for(const auto& e:*tls_) {
            if(!e.object_symbol||e.object_symbol>=object_.symbols.size()||object_.symbols[e.object_symbol].type!=SymbolType::Tls||
               (!e.reads&&!e.writes)||!tls_remaining_.emplace((uint64_t(e.function)<<32)|e.object_symbol,e).second) {
                reject("invalid checked TLS machine access identity");return std::move(out_);
            }
        }
        for(uint32_t section=1;section<object_.sections.size();++section) {
            const auto& sec=object_.sections[section];
            if(sec.kind!=SectionKind::Text)continue;
            const auto& ranges=by_section_[section];
            const auto& relocs=relocs_[section];
            uint64_t at=0;std::size_t ri=0;
            for(const auto* range:ranges) {
                if(!pad(sec,at,range->offset))return std::move(out_);
                if(ri<relocs.size()&&relocs[ri]->offset<range->offset) {
                    reject("native machine relocation in executable padding",range->object_symbol,relocs[ri]->offset);return std::move(out_);
                }
                if(parser) {
                    ParserReadback reader(object_,*parser,*range,relocs,symbols_,out_,ri);
                    if(!reader.run()) {
                        reject("native parser code differs from the checked role or transfers",
                               range->object_symbol,reader.offset());
                        return std::move(out_);
                    }
                } else if(!function(sec,*range,relocs,ri))return std::move(out_);
                at=range->offset+range->size;
            }
            if(!pad(sec,at,sec.size))return std::move(out_);
            if(ri!=relocs.size()) {
                reject("native machine relocation lacks owned instruction",kNone,relocs[ri]->offset);return std::move(out_);
            }
        }
        if(allocation_&&!allocation_seen_) {
            reject("provisional allocation has no matched actual retained machine function");return std::move(out_);
        }
        for(const auto& [key,use]:tls_remaining_)if(use.reads||use.writes) {
            reject("checked TLS memory access has no emitted relocation witness");break;
        }
        return std::move(out_);
    }
};
}
NativeStrictMachineResult ValidateNativeStrictParserForwardMachine(const object::ObjectFile& object,
    const std::vector<MachineFunctionRange>& ranges,const NativeStrictParserForward& forward) {
    return Validator(object,ranges,nullptr,nullptr,nullptr).forward(forward);
}
NativeStrictMachineResult ValidateNativeStrictParserMachine(const object::ObjectFile& object,
    const std::vector<MachineFunctionRange>& ranges,const NativeStrictParserMachinePlan& plan) {
    return Validator(object,ranges,nullptr,nullptr,nullptr).run(&plan);
}
NativeStrictMachineResult ValidateNativeStrictMachine(const object::ObjectFile& object,
                                                       const std::vector<MachineFunctionRange>& ranges,const std::unordered_set<uint32_t>* division_symbols,const std::vector<NativeStrictTlsMachineAccess>* tls,const NativeAllocationMachineIdentity* allocation) {
    return Validator(object,ranges,division_symbols,tls,allocation).run();
}
}
