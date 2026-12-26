// SPDX-License-Identifier: Apache-2.0
// This exact selected provider contract derives from the real linked worker
// and TLS objects, not a generic TLS/COMDAT exception. Ordinary runtime only.
namespace driver {
bool validate_native_sdk_worker_archive(const std::vector<uint8_t>& bytes,
                                         uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding worker archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=2||members[0].name!="worker.obj"||members[1].name!="tls.obj")
        return reject("requires exact worker.obj then tls.obj");
    using native::object::Relocation;
    struct Sym {std::string_view name; SymbolType type; Binding binding; Visibility vis;
        SectionKind kind; uint64_t value,size; bool undefined;};
    struct Site {uint64_t offset;uint32_t type;std::string_view name;int addend;};
    const std::vector<Sym> worker_symbols={
        {"_ZN12_GLOBAL__N_13runEPNS_6WorkerE",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x0,202,false},
        {"_ZN12_GLOBAL__N_15startEPNS_6WorkerEm",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0xf0,347,false},
        {"_ZN12_GLOBAL__N_17reclaimEPNS_6WorkerE",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x250,81,false},
        {"@cppgm_call_terminate",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x5c0,16,false},
        {"_ZN12_GLOBAL__N_16kernelElllllll",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x5d0,106,false},
        {"",SymbolType::None,Binding::Local,Visibility::Default,SectionKind::Text,0x681,0,false},
        {"cxcrt_thread_entry",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0xd0,11,false},
        {"cxcrt_thread_complete",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0xe0,13,false},
        {"cxcrt_thread_id",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x2b0,45,false},
        {"cxcrt_thread_yield",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x2e0,43,false},
        {"cxcrt_launch",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x310,256,false},
        {"cxcrt_join",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x410,188,false},
        {"cxcrt_hardware_concurrency",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x4d0,239,false},
        {"__cppgm_eh_top",SymbolType::Tls,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_eh_catch",SymbolType::None,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_eh_payload",SymbolType::Tls,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_make_tls",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_stack_bounds",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_clone",SymbolType::Function,Binding::Global,Visibility::Hidden,SectionKind::Text,0x63a,72,false},
        {"cxcrt_free_tls",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_allocate",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_worker_reserve",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_deallocate",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_worker_release",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cxa_begin_catch",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"_ZSt9terminatev",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_finish_thread",SymbolType::None,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true}};
    const std::vector<Site> worker_sites={
        {0x15,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x48,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x70,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x7c,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x8a,native::object::R_X86_64_PLT32,"__cppgm_eh_catch",-4},
        {0x93,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0xae,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0xb7,native::object::R_X86_64_TPOFF32,"__cppgm_eh_payload",0},
        {0xc4,native::object::R_X86_64_PLT32,"@cppgm_call_terminate",-4},
        {0xd5,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_13runEPNS_6WorkerE",-4},
        {0x17f,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x1c3,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x1d8,native::object::R_X86_64_PLT32,"cxcrt_make_tls",-4},
        {0x209,native::object::R_X86_64_PLT32,"cxcrt_stack_bounds",-4},
        {0x228,native::object::R_X86_64_PLT32,"cxcrt_clone",-4},
        {0x261,native::object::R_X86_64_PLT32,"cxcrt_free_tls",-4},
        {0x28d,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x2d1,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x301,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x35a,native::object::R_X86_64_PLT32,"cxcrt_allocate",-4},
        {0x3ab,native::object::R_X86_64_PLT32,"__cppgm_worker_reserve",-4},
        {0x3bb,native::object::R_X86_64_PLT32,"cxcrt_deallocate",-4},
        {0x3d7,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_15startEPNS_6WorkerEm",-4},
        {0x3ea,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_17reclaimEPNS_6WorkerE",-4},
        {0x3fa,native::object::R_X86_64_PLT32,"__cppgm_worker_release",-4},
        {0x403,native::object::R_X86_64_PLT32,"cxcrt_deallocate",-4},
        {0x429,native::object::R_X86_64_PLT32,"cxcrt_thread_id",-4},
        {0x472,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x4af,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_17reclaimEPNS_6WorkerE",-4},
        {0x4b8,native::object::R_X86_64_PLT32,"__cppgm_worker_release",-4},
        {0x4c0,native::object::R_X86_64_PLT32,"cxcrt_deallocate",-4},
        {0x500,native::object::R_X86_64_PLT32,"_ZN12_GLOBAL__N_16kernelElllllll",-4},
        {0x5c5,native::object::R_X86_64_PLT32,"__cxa_begin_catch",-4},
        {0x5ca,native::object::R_X86_64_PLT32,"_ZSt9terminatev",-4},
        {0x664,native::object::R_X86_64_PLT32,"cxcrt_thread_entry",-4},
        {0x669,native::object::R_X86_64_PLT32,"__cppgm_finish_thread",-4},
        {0x672,native::object::R_X86_64_PLT32,"cxcrt_thread_complete",-4}};
    const std::vector<Sym> tls_symbols={
        {"@cx__native__thread_abi__Control__Control__aggregate",SymbolType::Function,Binding::Local,Visibility::Default,SectionKind::Text,0x1d0,21,false},
        {"_ZN12_GLOBAL__N_114max_static_tlsE",SymbolType::Object,Binding::Local,Visibility::Default,SectionKind::Rodata,0x0,8,false},
        {"cxcrt_make_tls",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x0,318,false},
        {"cxcrt_free_tls",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x140,70,false},
        {"cxcrt_stack_bounds",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Text,0x190,59,false},
        {"_ZN2cx6native10thread_abi11self_offsetE",SymbolType::Object,Binding::Weak,Visibility::Default,SectionKind::Rodata,0x0,4,false},
        {"_ZN2cx6native10thread_abi14storage_offsetE",SymbolType::Object,Binding::Weak,Visibility::Default,SectionKind::Rodata,0x0,4,false},
        {"_ZN2cx6native10thread_abi12floor_offsetE",SymbolType::Object,Binding::Weak,Visibility::Default,SectionKind::Rodata,0x0,4,false},
        {"_ZN2cx6native10thread_abi14ceiling_offsetE",SymbolType::Object,Binding::Weak,Visibility::Default,SectionKind::Rodata,0x0,4,false},
        {"__cppgm_tls_template_start",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_tls_template_end",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_tls_block_start",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_tls_thread_pointer",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"__cppgm_tls_template_alignment",SymbolType::Object,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_allocate",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"memset",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cppgm_builtin_memcpy",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true},
        {"cxcrt_deallocate",SymbolType::Function,Binding::Global,Visibility::Default,SectionKind::Null,0x0,0,true}};
    const std::vector<Site> tls_sites={
        {0xc,native::object::R_X86_64_PC32,"__cppgm_tls_template_start",-4},
        {0x13,native::object::R_X86_64_PC32,"__cppgm_tls_template_end",-4},
        {0x1a,native::object::R_X86_64_PC32,"__cppgm_tls_block_start",-4},
        {0x21,native::object::R_X86_64_PC32,"__cppgm_tls_thread_pointer",-4},
        {0x28,native::object::R_X86_64_PC32,"__cppgm_tls_template_alignment",-4},
        {0xd2,native::object::R_X86_64_PLT32,"cxcrt_allocate",-4},
        {0xf0,native::object::R_X86_64_PLT32,"memset",-4},
        {0x102,native::object::R_X86_64_PC32,"__cppgm_tls_template_start",-4},
        {0x10b,native::object::R_X86_64_PLT32,"cppgm_builtin_memcpy",-4},
        {0x134,native::object::R_X86_64_PLT32,"@cx__native__thread_abi__Control__Control__aggregate",-4},
        {0x180,native::object::R_X86_64_PLT32,"cxcrt_deallocate",-4}};
    const std::map<std::string_view,uint32_t> offsets={
        {"_ZN2cx6native10thread_abi11self_offsetE",0},
        {"_ZN2cx6native10thread_abi14storage_offsetE",8},
        {"_ZN2cx6native10thread_abi12floor_offsetE",16},
        {"_ZN2cx6native10thread_abi14ceiling_offsetE",24}};
    std::map<std::string,size_t> definitions;
    for(size_t i=0;i<members.size();++i) {
        const auto& member=members[i];
        if(!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)
            return reject("invalid member extent");
        ObjectFile object;object.path=member.name;const auto first=bytes.begin()+member.offset;
        if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))return reject(why);
        if(object.architecture!=target_model::Architecture::X86_64)return reject("expected x86-64 ELF object");
        native::link::LinkInputValidationStats checked;
        if(!native::link::validate_x86_link_input(object,checked,why))return reject(why);
        const auto& expected=i?tls_symbols:worker_symbols;
        const auto& sites=i?tls_sites:worker_sites;
        if(object.symbols.size()!=expected.size()+1||object.groups.size()!=(i?4u:0u))
            return reject("unexpected symbol or immutable group count");
        std::set<std::string_view> seen;
        for(uint32_t n=1;n<object.symbols.size();++n) {
            const auto& sym=object.symbols[n];const std::string_view name=object.symbol_name(n);
            const auto want=std::find_if(expected.begin(),expected.end(),[&](const Sym& a){return a.name==name;});
            if(want==expected.end()||!seen.insert(name).second||sym.type!=want->type||
               sym.binding!=want->binding||sym.visibility!=want->vis||sym.value!=want->value||sym.size!=want->size||
               (sym.section==native::object::kUndefinedSection)!=want->undefined)
                return reject("unexpected symbol identity/type/extent "+std::string(name));
            if(want->undefined)continue;
            if(sym.section>=object.sections.size())return reject("unbounded defined symbol");
            const auto& section=object.sections[sym.section];
            if(section.kind!=want->kind||sym.value>section.size||sym.size>section.size-sym.value)
                return reject("unexpected defined symbol section");
            if(sym.binding!=Binding::Local&&!definitions.emplace(std::string(name),i).second)
                return reject("duplicate provider identity");
            if(sym.binding==Binding::Weak) {
                const auto offset=offsets.find(name);
                if(!i||offset==offsets.end()||section.group>=object.groups.size()||section.size!=4||section.align!=4||
                   section.bytes!=std::vector<uint8_t>{static_cast<uint8_t>(offset->second),0,0,0}||
                   !section.relocations.empty())return reject("unexpected immutable control offset bytes");
                const auto& group=object.groups[section.group];
                if(group.signature!=n||group.sections.size()!=1||group.sections[0]!=sym.section)
                    return reject("unexpected immutable control offset group");
            } else if(section.group!=native::object::kNoGroup)return reject("unexpected grouped non-offset symbol");
        }
        if(seen.size()!=expected.size())return reject("missing exact provider symbol");
        unsigned text=0,rodata=0,grouped=0;
        for(const auto& section:object.sections) {
            if(section.kind==SectionKind::Text) {
                if(++text!=1||section.group!=native::object::kNoGroup||section.align!=16||
                   section.size!=(i?0x1e5u:0x682u)||section.bytes.size()!=section.size||
                   section.relocations.size()!=sites.size())return reject("unexpected member text shape");
                std::set<uint64_t> matched;
                for(const Relocation& rel:section.relocations) {
                    const auto want=std::find_if(sites.begin(),sites.end(),[&](const Site& a){return a.offset==rel.offset;});
                    if(want==sites.end()||!matched.insert(rel.offset).second||rel.symbol>=object.symbols.size()||
                       rel.type!=want->type||rel.addend!=want->addend||object.symbol_name(rel.symbol)!=want->name||
                       rel.offset<1||rel.offset>section.bytes.size()||section.bytes.size()-rel.offset<4)
                        return reject("unexpected worker relocation identity/type/addend/site");
                    const auto at=static_cast<size_t>(rel.offset);const auto& b=section.bytes;
                    if(b[at]||b[at+1]||b[at+2]||b[at+3])return reject("unexpected relocation placeholder");
                    if(rel.type==native::object::R_X86_64_TPOFF32) {
                        if(want->name=="__cppgm_eh_top") {
                            if(!selected_eh_top_site(object,section,rel))return reject("unexpected worker EH top encoding");
                        } else if(i||want->name!="__cppgm_eh_payload"||at<5||!std::equal(b.begin()+at-5,b.begin()+at,
                                   std::array<uint8_t,5>{0x64,0x4c,0x8b,0x04,0x25}.begin()))
                            return reject("unexpected worker EH payload encoding");
                    } else if(rel.type==native::object::R_X86_64_PLT32) {
                        if(b[at-1]!=0xe8)return reject("unexpected worker direct call encoding");
                    } else if(rel.type==native::object::R_X86_64_PC32) {
                        if(!i||at<3||b[at-2]!=0x8d||(b[at-1]&0xc7)!=5||
                           (b[at-3]!=0x48&&b[at-3]!=0x4c))return reject("unexpected TLS boundary address encoding");
                    } else return reject("unexpected relocation kind");
                }
            } else if(section.kind==SectionKind::Rodata) {
                if(!i||!section.relocations.empty())return reject("unexpected worker readonly material");
                if(section.group!=native::object::kNoGroup) {
                    if(++grouped>4||section.size!=4||section.align!=4)return reject("unexpected immutable offset section");
                } else {
                    if(++rodata!=1||section.size!=8||section.align!=8||
                       section.bytes!=std::vector<uint8_t>{0,0,0,1,0,0,0,0})return reject("unexpected static TLS bound");
                }
            } else if(section.kind==SectionKind::Data||section.kind==SectionKind::Bss||
                      section.kind==SectionKind::TlsData||section.kind==SectionKind::TlsBss||
                      section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray||!section.relocations.empty())
                return reject("unexpected writable/lifecycle/TLS material");
        }
        if(text!=1||rodata!=(i?1u:0u)||grouped!=(i?4u:0u))return reject("missing exact loaded section closure");
    }
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=definitions.size())
        return reject("required GNU32 index does not cover actual worker definitions");
    std::set<std::string> indexed;
    for(const auto& entry:index.entries) {
        const auto it=definitions.find(entry.name);
        if(it==definitions.end()||it->second!=entry.member||!indexed.insert(entry.name).second)
            return reject("worker index/member definition mismatch: "+entry.name);
    }
    member_count=2;return true;
}
}
