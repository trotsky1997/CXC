// SPDX-License-Identifier: Apache-2.0
// Included exactly once by native_sdk_archive_validation.cpp. The finite
// actual selected stdexcept provider is not a generic COMDAT allowance.
namespace driver {
bool validate_native_sdk_stdexcept_archive(const std::vector<uint8_t>& bytes,
                                            uint64_t& member_count,std::string& error)
{
    member_count=0;error.clear();
    const auto reject=[&](std::string why){error="native freestanding stdexcept archive: "+std::move(why);return false;};
    if(bytes.empty()||bytes.size()>kArchiveLimit)return reject("size outside bounded profile");
    constexpr std::string_view substr_helper="_ZN2cx2rt23native_exception_detail30throw_view_substr_out_of_rangeEv";
    constexpr std::string_view substr_literal="@__strlit__1";
    constexpr uint64_t substr_offset=0x3f0;
    constexpr uint8_t substr_code[]={
        0x55,0x48,0x89,0xe5,0x48,0x83,0xec,0x08,0x53,0xbf,0x10,0,0,0,
        0xe8,0,0,0,0,0x48,0x8b,0xd8,0x48,0x8d,0x35,0,0,0,0,
        0x48,0x8b,0xfb,0xe8,0,0,0,0,0x48,0x8d,0x35,0,0,0,0,
        0x48,0x8d,0x15,0,0,0,0,0x48,0x8b,0xfb,0xe8,0,0,0,0,0x5b,0xc9,0xc3};
    constexpr char substr_message[]="string_view::substr position out of range";
    static_assert(sizeof(substr_code)==62&&sizeof(substr_message)==42);
    struct SubstrRelocation {uint64_t offset;uint32_t type;std::string_view name;};
    constexpr SubstrRelocation substr_relocations[]={
        {0x0f,native::object::R_X86_64_PLT32,"__cxa_allocate_exception"},
        {0x19,native::object::R_X86_64_PC32,substr_literal},
        {0x21,native::object::R_X86_64_PLT32,"_ZNSt12out_of_rangeC1EPKc"},
        {0x28,native::object::R_X86_64_PC32,"_ZTISt12out_of_range"},
        {0x2f,native::object::R_X86_64_PC32,"_ZNSt12out_of_rangeD1Ev"},
        {0x37,native::object::R_X86_64_PLT32,"__cxa_throw"}};
    // CP77 actual provider: eight new ungrouped callable definitions and
    // exactly the observed relocation tuples within their appended region.
    struct OverflowCallable {uint64_t offset,size;};
    const std::map<std::string_view,OverflowCallable> overflow_callables={
        {"_ZNSt14overflow_errorC2EPKc",{0x2870,159}},
        {"_ZNSt14overflow_errorC1EPKc",{0x2910,159}},
        {"_ZNSt14overflow_errorC2ERKS_",{0x29b0,159}},
        {"_ZNSt14overflow_errorC1ERKS_",{0x2a50,159}},
        {"_ZNSt14overflow_erroraSERKS_",{0x2af0,26}},
        {"_ZNSt14overflow_errorD2Ev",{0x2b10,155}},
        {"_ZNSt14overflow_errorD0Ev",{0x2bb0,305}},
        {"_ZNSt14overflow_errorD1Ev",{0x2cf0,155}},
    };
    struct OverflowRelocation {uint64_t offset;uint32_t type;std::string_view target;int64_t addend;};
    constexpr OverflowRelocation overflow_relocations[]={
        {0x287d,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorC2EPKc",-4},
        {0x288a,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x28c1,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x28c8,native::object::R_X86_64_PC32,"_ZTVSt14overflow_error",12},
        {0x28d8,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x28e4,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x28ef,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x28f8,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2904,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2909,native::object::R_X86_64_PLT32,"__cppgm_eh_dispatch",-4},
        {0x291d,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorC2EPKc",-4},
        {0x292a,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2961,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2968,native::object::R_X86_64_PC32,"_ZTVSt14overflow_error",12},
        {0x2978,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2984,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x298f,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2998,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x29a4,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x29a9,native::object::R_X86_64_PLT32,"__cppgm_eh_dispatch",-4},
        {0x29bd,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorC2ERKS_",-4},
        {0x29ca,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2a01,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2a08,native::object::R_X86_64_PC32,"_ZTVSt14overflow_error",12},
        {0x2a18,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2a24,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2a2f,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2a38,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2a44,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2a49,native::object::R_X86_64_PLT32,"__cppgm_eh_dispatch",-4},
        {0x2a5d,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorC2ERKS_",-4},
        {0x2a6a,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2aa1,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2aa8,native::object::R_X86_64_PC32,"_ZTVSt14overflow_error",12},
        {0x2ab8,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2ac4,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2acf,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2ad8,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2ae4,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2ae9,native::object::R_X86_64_PLT32,"__cppgm_eh_dispatch",-4},
        {0x2b00,native::object::R_X86_64_PLT32,"_ZNSt13runtime_erroraSERKS_",-4},
        {0x2b25,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2b5c,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2b63,native::object::R_X86_64_PC32,"_ZTVSt14overflow_error",12},
        {0x2b6f,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2b7b,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2b80,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2b8b,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2b94,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2ba0,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2ba5,native::object::R_X86_64_PLT32,"__cppgm_eh_dispatch",-4},
        {0x2bc8,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2bff,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c06,native::object::R_X86_64_PC32,"_ZTVSt14overflow_error",12},
        {0x2c12,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c1e,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c2e,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c65,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c6a,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2c73,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c7f,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c8a,native::object::R_X86_64_PLT32,"cppgm_builtin_operator_delete",-4},
        {0x2c93,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2c9f,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2ca4,native::object::R_X86_64_PLT32,"__cppgm_eh_dispatch",-4},
        {0x2cad,native::object::R_X86_64_PLT32,"cppgm_builtin_operator_delete",-4},
        {0x2cb8,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2cc1,native::object::R_X86_64_PLT32,"cppgm_builtin_operator_delete",-4},
        {0x2cca,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2cd6,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2cdb,native::object::R_X86_64_PLT32,"__cppgm_eh_dispatch",-4},
        {0x2d05,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2d3c,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2d43,native::object::R_X86_64_PC32,"_ZTVSt14overflow_error",12},
        {0x2d4f,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2d5b,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2d60,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2d6b,native::object::R_X86_64_PLT32,"_ZNSt13runtime_errorD2Ev",-4},
        {0x2d74,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2d80,native::object::R_X86_64_TPOFF32,"__cppgm_eh_top",0},
        {0x2d85,native::object::R_X86_64_PLT32,"__cppgm_eh_dispatch",-4},
    };
    constexpr uint64_t overflow_begin=0x2870,overflow_end=0x2d90;
    std::set<uint64_t> overflow_relocations_seen;
    const std::set<std::string_view> functions={
        substr_helper,
        "_ZN2cx2rt23native_exception_detail13message_ownerC2EPKc",
        "_ZN2cx2rt23native_exception_detail13message_ownerC1EPKc",
        "_ZN2cx2rt23native_exception_detail13message_ownerC2EPKcm",
        "_ZN2cx2rt23native_exception_detail13message_ownerC1EPKcm",
        "_ZN2cx2rt23native_exception_detail13message_ownerC2ERKS2_",
        "_ZN2cx2rt23native_exception_detail13message_ownerC1ERKS2_",
        "_ZN2cx2rt23native_exception_detail13message_owneraSERKS2_",
        "_ZN2cx2rt23native_exception_detail13message_ownerD2Ev",
        "_ZN2cx2rt23native_exception_detail13message_ownerD1Ev",
        "_ZNK2cx2rt23native_exception_detail13message_owner4whatEv",
        "_ZNSt11logic_errorC2EPKc",
        "_ZNSt11logic_errorC1EPKc",
        "_ZNSt11logic_errorC2EPKcm",
        "_ZNSt11logic_errorC1EPKcm",
        "_ZNSt11logic_errorC2ERKS_",
        "_ZNSt11logic_errorC1ERKS_",
        "_ZNSt11logic_erroraSERKS_",
        "_ZNSt11logic_errorD2Ev",
        "_ZNSt11logic_errorD0Ev",
        "_ZNSt11logic_errorD1Ev",
        "_ZNKSt11logic_error4whatEv",
        "_ZNSt13runtime_errorC2EPKc",
        "_ZNSt13runtime_errorC1EPKc",
        "_ZNSt13runtime_errorC2EPKcm",
        "_ZNSt13runtime_errorC1EPKcm",
        "_ZNSt13runtime_errorC2ERKS_",
        "_ZNSt13runtime_errorC1ERKS_",
        "_ZNSt13runtime_erroraSERKS_",
        "_ZNSt13runtime_errorD2Ev",
        "_ZNSt13runtime_errorD0Ev",
        "_ZNSt13runtime_errorD1Ev",
        "_ZNKSt13runtime_error4whatEv",
        "_ZNSt12length_errorC2EPKc",
        "_ZNSt12length_errorC1EPKc",
        "_ZNSt12length_errorC2ERKS_",
        "_ZNSt12length_errorC1ERKS_",
        "_ZNSt12length_erroraSERKS_",
        "_ZNSt12length_errorD2Ev",
        "_ZNSt12length_errorD0Ev",
        "_ZNSt12length_errorD1Ev",
        "_ZNSt16invalid_argumentC2EPKc",
        "_ZNSt16invalid_argumentC1EPKc",
        "_ZNSt16invalid_argumentC2ERKS_",
        "_ZNSt16invalid_argumentC1ERKS_",
        "_ZNSt16invalid_argumentaSERKS_",
        "_ZNSt16invalid_argumentD2Ev",
        "_ZNSt16invalid_argumentD0Ev",
        "_ZNSt16invalid_argumentD1Ev",
        "_ZNSt12out_of_rangeC2EPKc",
        "_ZNSt12out_of_rangeC1EPKc",
        "_ZNSt12out_of_rangeC2ERKS_",
        "_ZNSt12out_of_rangeC1ERKS_",
        "_ZNSt12out_of_rangeaSERKS_",
        "_ZNSt12out_of_rangeD2Ev",
        "_ZNSt12out_of_rangeD0Ev",
        "_ZNSt12out_of_rangeD1Ev",
        "_ZNSt14overflow_errorC2EPKc",
        "_ZNSt14overflow_errorC1EPKc",
        "_ZNSt14overflow_errorC2ERKS_",
        "_ZNSt14overflow_errorC1ERKS_",
        "_ZNSt14overflow_erroraSERKS_",
        "_ZNSt14overflow_errorD2Ev",
        "_ZNSt14overflow_errorD0Ev",
        "_ZNSt14overflow_errorD1Ev",
    };
    const std::set<std::string_view> local_functions={
        "_ZN2cx2rt23native_exception_detail12_GLOBAL__N_17payloadEPNS1_13message_blockE",
        "_ZN2cx2rt23native_exception_detail12_GLOBAL__N_16createEPKcm",
        "_ZN2cx2rt23native_exception_detail12_GLOBAL__N_16retainEPNS1_13message_blockE",
        "_ZN2cx2rt23native_exception_detail12_GLOBAL__N_17releaseEPNS1_13message_blockE",
        "@cx__rt__inline_slot_detail__placement_address__placement_address__aggregate",
    };
    const std::set<std::string_view> expected_imports={
        "__cxa_allocate_exception",
        "_ZTISt9bad_alloc",
        "_ZNSt9bad_allocD1Ev",
        "__cxa_throw",
        "__cxa_throw_bad_array_new_length",
        "cppgm_builtin_operator_new_array",
        "memcpy",
        "cppgm_builtin_operator_delete_array",
        "strlen",
        "__cppgm_eh_top",
        "__cppgm_eh_dispatch",
        "_ZNSt9exceptionD2Ev",
        "cppgm_builtin_operator_delete",
        "_ZTVSt9bad_alloc",
        "_ZTVSt9exception",
        "_ZTVN10__cxxabiv117__class_type_infoE",
        "_ZTVN10__cxxabiv120__si_class_type_infoE",
    };
    const std::set<std::string_view> tables={
        "_ZTVSt11logic_error","_ZTVSt13runtime_error","_ZTVSt12length_error","_ZTVSt16invalid_argument","_ZTVSt12out_of_range","_ZTVSt14overflow_error"};
    // Three actual paired constructor groups, and four exact single
    // callable groups. Signatures and member definitions are separate facts.
    constexpr std::string_view alloc_pair="__cppgm_comdat_exports.19:_ZNSt9bad_allocC1Ev19:_ZNSt9bad_allocC2Ev";
    constexpr std::string_view block_pair="__cppgm_comdat_exports.54:_ZN2cx2rt23native_exception_detail13message_blockC1EPh54:_ZN2cx2rt23native_exception_detail13message_blockC2EPh";
    constexpr std::string_view count_pair="__cppgm_comdat_exports.49:_ZN2cx2rt20native_shared_detail12strong_countC1Em49:_ZN2cx2rt20native_shared_detail12strong_countC2Em";
    const std::set<std::string_view> paired={alloc_pair,block_pair,count_pair};
    struct WeakFunction {std::string_view signature;uint64_t size;};
    const std::map<std::string_view,WeakFunction> weak_functions={
        {"_ZNSt9bad_allocC1Ev",{alloc_pair,159}},{"_ZNSt9bad_allocC2Ev",{alloc_pair,159}},
        {"_ZnwmN2cx2rt18inline_slot_detail17placement_addressE",{"_ZnwmN2cx2rt18inline_slot_detail17placement_addressE",18}},
        {"_ZN2cx2rt23native_exception_detail13message_blockC1EPh",{block_pair,35}},
        {"_ZN2cx2rt23native_exception_detail13message_blockC2EPh",{block_pair,35}},
        {"_ZN2cx2rt20native_shared_detail12strong_count10try_retainEv",{"_ZN2cx2rt20native_shared_detail12strong_count10try_retainEv",82}},
        {"_ZN2cx2rt20native_shared_detail12strong_count11release_oneEv",{"_ZN2cx2rt20native_shared_detail12strong_count11release_oneEv",60}},
        {"_ZNSt9exceptionC2Ev",{"_ZNSt9exceptionC2Ev",16}},
        {"_ZN2cx2rt20native_shared_detail12strong_countC1Em",{count_pair,28}},
        {"_ZN2cx2rt20native_shared_detail12strong_countC2Em",{count_pair,28}}};
    // Exact RTTI for six newly owned classes and the already selected
    // base class identity; no other RTTI material may be admitted.
    const std::map<std::string_view,uint64_t> rtti={
        {"_ZTSSt11logic_error",16},{"_ZTSSt9exception",13},{"_ZTISt9exception",16},
        {"_ZTISt11logic_error",24},{"_ZTSSt13runtime_error",18},{"_ZTISt13runtime_error",24},
        {"_ZTSSt12length_error",17},{"_ZTISt12length_error",24},
        {"_ZTSSt16invalid_argument",21},{"_ZTISt16invalid_argument",24},
        {"_ZTSSt12out_of_range",17},{"_ZTISt12out_of_range",24},
        {"_ZTSSt14overflow_error",19},{"_ZTISt14overflow_error",24}};
    std::map<std::string_view,uint64_t> group_text;
    for(const auto& [name,fn]:weak_functions) {
        const auto [i,added]=group_text.emplace(fn.signature,fn.size);
        if(!added&&i->second!=fn.size)return reject("inconsistent expected callable extent");
    }
    std::vector<archive::Member> members;std::string why;
    if(!archive::members(bytes,members,why))return reject(why);
    if(members.size()!=1||members[0].name!="stdexcept.obj")return reject("requires exactly actual stdexcept.obj");
    const auto& member=members[0];
    if(!member.size||member.offset>bytes.size()||member.size>bytes.size()-member.offset)return reject("invalid member extent");
    ObjectFile object;object.path=member.name;const auto first=bytes.begin()+member.offset;
    if(!native::object::decode_elf_object(std::vector<uint8_t>(first,first+member.size),object,why))return reject(why);
    if(object.architecture!=target_model::Architecture::X86_64)return reject("expected x86-64 ELF object");
    native::link::LinkInputValidationStats checked;
    if(!native::link::validate_x86_link_input(object,checked,why))return reject(why);
    if(object.groups.size()!=group_text.size()+rtti.size())return reject("unexpected stdexcept COMDAT count");
    std::map<std::string_view,uint32_t> group_indices;
    for(uint32_t i=0;i<object.groups.size();++i) {
        const auto& g=object.groups[i];
        if(!g.signature||g.signature>=object.symbols.size()||g.sections.size()!=1)return reject("unexpected stdexcept group extent");
        const auto& sym=object.symbols[g.signature];const std::string_view name=object.symbol_name(g.signature);
        if(!sym.section||sym.section>=object.sections.size()||sym.section!=g.sections[0]||
           sym.value||sym.visibility!=Visibility::Default||!group_indices.emplace(name,i).second)
            return reject("unexpected stdexcept group identity");
        const auto& section=object.sections[sym.section];
        if(section.group!=i)return reject("unexpected stdexcept group ownership");
        if(const auto text=group_text.find(name);text!=group_text.end()) {
            if(section.kind!=SectionKind::Text||section.size!=text->second)return reject("unexpected stdexcept callable group extent");
            if(paired.count(name)) {
                if(sym.binding!=Binding::Local||sym.type!=SymbolType::None||sym.size)return reject("unexpected paired stdexcept constructor signature");
            } else if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Function||sym.size!=text->second)
                return reject("unexpected single stdexcept callable signature");
        } else if(const auto identity=rtti.find(name);identity!=rtti.end()) {
            if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Object||sym.size!=identity->second||
               section.kind!=SectionKind::Rodata||section.size!=sym.size)return reject("unexpected stdexcept RTTI group extent");
            if(name.starts_with("_ZTS")) {
                const auto spelling=name.substr(4);
                if(section.bytes.size()!=spelling.size()+1||section.bytes.back()!=0||
                   !std::equal(spelling.begin(),spelling.end(),section.bytes.begin()))
                    return reject("unexpected stdexcept RTTI type-name bytes");
            }
        } else return reject("unexpected stdexcept COMDAT identity "+std::string(name));
    }
    std::set<std::string_view> imports,used_imports,definitions,locals;
    std::map<std::string_view,uint32_t> object_symbols;
    size_t text_sections=0,rodata_sections=0,pc32_relocations=0,plt32_relocations=0,rodata_relocations=0,eh_sites=0;
    unsigned substr_relocations_seen=0;
    for(uint32_t i=1;i<object.sections.size();++i) {
        const auto& section=object.sections[i];size_t expected_eh=0,section_eh=0;
        if(section.kind==SectionKind::Text) {
            ++text_sections;
            if(section.group==native::object::kNoGroup) {
                if(section.size!=0x2d99)return reject("unexpected stdexcept ungrouped text extent");
                if(section.bytes.size()<substr_offset+sizeof(substr_code)||
                   !std::equal(substr_code,substr_code+sizeof(substr_code),section.bytes.begin()+substr_offset))
                    return reject("unexpected stdexcept substr helper code bytes");
                expected_eh=384;
            } else {
                if(section.group>=object.groups.size())return reject("unexpected stdexcept text group");
                if(object.symbol_name(object.groups[section.group].signature)==alloc_pair)expected_eh=6;
            }
        } else if(section.kind==SectionKind::Rodata) {
            ++rodata_sections;
            if(section.group==native::object::kNoGroup) {
                if(section.size!=288)return reject("unexpected stdexcept vtable section extent");
                if(section.bytes.size()<48||
                   !std::equal(substr_message,substr_message+sizeof(substr_message),section.bytes.begin())||
                   std::any_of(section.bytes.begin()+sizeof(substr_message),section.bytes.begin()+48,[](uint8_t b){return b!=0;}))
                    return reject("unexpected stdexcept substr diagnostic bytes");
            }
        } else if(section.size&&(section.kind!=SectionKind::Metadata&&section.kind!=SectionKind::MetadataStrings))
            return reject("unexpected stdexcept writable, TLS, lifecycle or other loaded material");
        for(const auto& rel:section.relocations) {
            if(rel.symbol>=object.symbols.size())return reject("invalid stdexcept relocation symbol");
            const std::string_view name=object.symbol_name(rel.symbol);
            if(section.kind==SectionKind::Text&&section.group==native::object::kNoGroup&&
               rel.offset>=substr_offset&&rel.offset-substr_offset<sizeof(substr_code)) {
                unsigned i=0;
                for(;i<6&&substr_relocations[i].offset!=rel.offset-substr_offset;++i){}
                if(i==6||(substr_relocations_seen&(1u<<i))||rel.type!=substr_relocations[i].type||
                   name!=substr_relocations[i].name||rel.addend!=-4)
                    return reject("unexpected stdexcept substr helper relocation");
                substr_relocations_seen|=1u<<i;
            }
            if(section.kind==SectionKind::Text&&section.group==native::object::kNoGroup&&
               rel.offset>=overflow_begin&&rel.offset<overflow_end) {
                const auto found=std::find_if(overflow_relocations,overflow_relocations+sizeof(overflow_relocations)/sizeof(overflow_relocations[0]),
                    [&](const auto& expected){return expected.offset==rel.offset;});
                if(found==overflow_relocations+sizeof(overflow_relocations)/sizeof(overflow_relocations[0])||!overflow_relocations_seen.insert(rel.offset).second||
                   rel.type!=found->type||name!=found->target||rel.addend!=found->addend)
                    return reject("unexpected stdexcept overflow_error callable relocation");
            }
            if(section.kind==SectionKind::Rodata&&section.group==native::object::kNoGroup&&rel.offset<48)
                return reject("unexpected stdexcept substr diagnostic relocation");
            if(expected_imports.count(name))used_imports.insert(name);
            if(rel.type==native::object::R_X86_64_TPOFF32||name==kSelectedEhTop) {
                if(!selected_eh_top_site(object,section,rel))return reject("unexpected stdexcept EH TLS relocation");
                ++eh_sites;++section_eh;
            } else if(section.kind==SectionKind::Text) {
                if(rel.type==native::object::R_X86_64_PC32)++pc32_relocations;
                else if(rel.type==native::object::R_X86_64_PLT32)++plt32_relocations;
                else return reject("unexpected stdexcept text relocation");
            } else if(section.kind==SectionKind::Rodata) {
                ++rodata_relocations;
                if(rel.type!=native::object::R_X86_64_64)return reject("unexpected stdexcept rodata relocation");
            } else return reject("unexpected stdexcept relocation section");
        }
        if(section_eh!=expected_eh)return reject("unexpected stdexcept EH TLS section count");
    }
    if(substr_relocations_seen!=63)return reject("missing exact stdexcept substr helper relocation closure");
    if(overflow_relocations_seen.size()!=sizeof(overflow_relocations)/sizeof(overflow_relocations[0]))
        return reject("missing exact stdexcept overflow_error relocation closure");
    if(text_sections!=8||rodata_sections!=15||pc32_relocations!=51||plt32_relocations!=242||rodata_relocations!=44||eh_sites!=390)
        return reject("unexpected stdexcept text/rodata relocation closure");
    for(uint32_t n=1;n<object.symbols.size();++n) {
        const auto& sym=object.symbols[n];const std::string_view name=object.symbol_name(n);
        if(sym.binding==Binding::Local) {
            if(!locals.insert(name).second||!sym.section||sym.section>=object.sections.size()||
               sym.visibility!=Visibility::Default)return reject("unexpected local stdexcept identity");
            const auto& section=object.sections[sym.section];
            if(paired.count(name)) {
                if(sym.type!=SymbolType::None||sym.size||sym.value||section.group!=group_indices.at(name)||
                   object.groups[section.group].signature!=n)return reject("unexpected paired stdexcept constructor identity");
            } else if(name==substr_literal) {
                if(sym.type!=SymbolType::Object||sym.value||sym.size!=sizeof(substr_message)||
                   section.kind!=SectionKind::Rodata||section.group!=native::object::kNoGroup||section.size!=288)
                    return reject("unexpected stdexcept substr diagnostic identity");
            } else if(!local_functions.count(name)||sym.type!=SymbolType::Function||!sym.size||
                      sym.value>section.size||sym.size>section.size-sym.value||
                      section.kind!=SectionKind::Text||section.group!=native::object::kNoGroup)
                return reject("unexpected local stdexcept function "+std::string(name));
            continue;
        }
        if(!sym.section) {
            const auto expected_type=name==kSelectedEhTop?SymbolType::Tls:
                name=="__cppgm_eh_dispatch"?SymbolType::None:
                (name.starts_with("_ZTV")||name.starts_with("_ZTI"))?SymbolType::Object:SymbolType::Function;
            if(sym.binding!=Binding::Global||sym.visibility!=Visibility::Default||sym.size||sym.value||
               sym.type!=expected_type||(name==kSelectedEhTop&&!selected_eh_top_import(object,n))||!expected_imports.count(name)||!imports.insert(name).second)
                return reject("unproved stdexcept external import "+std::string(name));
            continue;
        }
        if(sym.visibility!=Visibility::Default||sym.section>=object.sections.size()||!sym.size||
           sym.value>object.sections[sym.section].size||sym.size>object.sections[sym.section].size-sym.value||
           !definitions.insert(name).second)return reject("unexpected stdexcept definition extent "+std::string(name));
        const auto& section=object.sections[sym.section];
        if(functions.count(name)) {
            if(sym.binding!=Binding::Global||sym.type!=SymbolType::Function||section.kind!=SectionKind::Text||
               section.group!=native::object::kNoGroup)return reject("unexpected strong stdexcept callable");
            if(const auto overflow=overflow_callables.find(name);overflow!=overflow_callables.end()&&
               (sym.value!=overflow->second.offset||sym.size!=overflow->second.size))
                return reject("unexpected stdexcept overflow_error callable extent");
            if(name==substr_helper&&(sym.value!=substr_offset||sym.size!=sizeof(substr_code)))
                return reject("unexpected stdexcept substr helper extent");
        } else if(tables.count(name)) {
            if(sym.binding!=Binding::Global||sym.type!=SymbolType::Object||section.kind!=SectionKind::Rodata||
               section.group!=native::object::kNoGroup||sym.size!=40)return reject("unexpected stdexcept vtable");
            if(name=="_ZTVSt14overflow_error"&&sym.value!=248)return reject("unexpected stdexcept overflow_error vtable extent");
            object_symbols.emplace(name,n);
        } else if(const auto f=weak_functions.find(name);f!=weak_functions.end()) {
            if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Function||section.kind!=SectionKind::Text||sym.value||
               section.group!=group_indices.at(f->second.signature)||sym.size!=f->second.size||sym.size!=section.size)
                return reject("unexpected weak stdexcept callable");
        } else if(rtti.count(name)) {
            if(sym.binding!=Binding::Weak||sym.type!=SymbolType::Object||section.kind!=SectionKind::Rodata||
               sym.value||sym.size!=rtti.at(name)||section.group!=group_indices.at(name)||
               object.groups[section.group].signature!=n)return reject("unexpected stdexcept RTTI identity");
            object_symbols.emplace(name,n);
        } else return reject("unexpected stdexcept export "+std::string(name));
    }
    if(imports!=expected_imports||used_imports!=expected_imports||
       definitions.size()!=functions.size()+tables.size()+weak_functions.size()+rtti.size()||
       locals.size()!=local_functions.size()+paired.size()+1||!locals.count(substr_literal)||
       object_symbols.size()!=tables.size()+rtti.size())return reject("missing exact stdexcept ABI identity closure");
    // Independent exact vtable and RTTI relocation slot identities. Six
    // vtables each have a zero offset-to-top word, actual destructor
    // C++ variants, and the real inherited or overriding what().
    using Slot=std::pair<std::string_view,int64_t>;
    const auto slots=[&](std::string_view name,const std::vector<Slot>& wanted,uint64_t first_offset) {
        const auto& sym=object.symbols[object_symbols.at(name)];
        const auto& section=object.sections[sym.section];unsigned seen=0;
        if(first_offset&&(sym.value>section.bytes.size()||first_offset>section.bytes.size()-sym.value||
           std::any_of(section.bytes.begin()+sym.value,section.bytes.begin()+sym.value+first_offset,[](uint8_t b){return b!=0;})))return false;
        for(const auto& rel:section.relocations)if(rel.offset>=sym.value&&rel.offset-sym.value<sym.size) {
            const auto off=rel.offset-sym.value;
            if(off<first_offset||(off-first_offset)%8)return false;
            const size_t n=(off-first_offset)/8;
            if(n>=wanted.size()||(seen&(1u<<n))||object.symbol_name(rel.symbol)!=wanted[n].first||rel.addend!=wanted[n].second)return false;
            seen|=1u<<n;
        }
        return seen==(1u<<wanted.size())-1;
    };
    if(!slots("_ZTVSt11logic_error",{{"_ZTISt11logic_error",0},{"_ZNSt11logic_errorD1Ev",0},{"_ZNSt11logic_errorD0Ev",0},{"_ZNKSt11logic_error4whatEv",0}},8)||
       !slots("_ZTVSt13runtime_error",{{"_ZTISt13runtime_error",0},{"_ZNSt13runtime_errorD1Ev",0},{"_ZNSt13runtime_errorD0Ev",0},{"_ZNKSt13runtime_error4whatEv",0}},8)||
       !slots("_ZTVSt12length_error",{{"_ZTISt12length_error",0},{"_ZNSt12length_errorD1Ev",0},{"_ZNSt12length_errorD0Ev",0},{"_ZNKSt11logic_error4whatEv",0}},8)||
       !slots("_ZTVSt16invalid_argument",{{"_ZTISt16invalid_argument",0},{"_ZNSt16invalid_argumentD1Ev",0},{"_ZNSt16invalid_argumentD0Ev",0},{"_ZNKSt11logic_error4whatEv",0}},8)||
       !slots("_ZTVSt12out_of_range",{{"_ZTISt12out_of_range",0},{"_ZNSt12out_of_rangeD1Ev",0},{"_ZNSt12out_of_rangeD0Ev",0},{"_ZNKSt11logic_error4whatEv",0}},8)||
       !slots("_ZTVSt14overflow_error",{{"_ZTISt14overflow_error",0},{"_ZNSt14overflow_errorD1Ev",0},{"_ZNSt14overflow_errorD0Ev",0},{"_ZNKSt13runtime_error4whatEv",0}},8)||
       !slots("_ZTISt9exception",{{"_ZTVN10__cxxabiv117__class_type_infoE",16},{"_ZTSSt9exception",0}},0)||
       !slots("_ZTISt11logic_error",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt11logic_error",0},{"_ZTISt9exception",0}},0)||
       !slots("_ZTISt13runtime_error",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt13runtime_error",0},{"_ZTISt9exception",0}},0)||
       !slots("_ZTISt12length_error",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt12length_error",0},{"_ZTISt11logic_error",0}},0)||
       !slots("_ZTISt16invalid_argument",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt16invalid_argument",0},{"_ZTISt11logic_error",0}},0)||
       !slots("_ZTISt12out_of_range",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt12out_of_range",0},{"_ZTISt11logic_error",0}},0)||
       !slots("_ZTISt14overflow_error",{{"_ZTVN10__cxxabiv120__si_class_type_infoE",16},{"_ZTSSt14overflow_error",0},{"_ZTISt13runtime_error",0}},0)||
       !slots("_ZTSSt14overflow_error",{},0)||
       !slots("_ZTSSt12out_of_range",{},0)||
       !slots("_ZTSSt9exception",{},0)||!slots("_ZTSSt11logic_error",{},0)||!slots("_ZTSSt13runtime_error",{},0)||
       !slots("_ZTSSt12length_error",{},0)||!slots("_ZTSSt16invalid_argument",{},0))
        return reject("stdexcept vtable/RTTI pointer slot identity mismatch");
    const auto index=archive::symbol_index(bytes,members);
    if(!index.supported||index.format!="gnu32"||index.offset_bits!=32||index.entries.size()!=definitions.size())
        return reject("required GNU32 index does not cover actual stdexcept definitions");
    std::set<std::string_view> indexed;
    for(const auto& entry:index.entries)
        if(entry.member!=0||!definitions.count(entry.name)||!indexed.insert(entry.name).second)
            return reject("stdexcept index/member definition mismatch: "+entry.name);
    member_count=1;return true;
}
}
