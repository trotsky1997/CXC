// SPDX-License-Identifier: Apache-2.0
// A single retained entry. The ordinary closed-world decoder still
// rejects every undefined transfer. Only this independently bound edge
// may leave the object, with both borrowed arguments passed untouched.
    NativeStrictMachineResult forward(const NativeStrictParserForward& f) {
        if(!check_object()||!check_ranges())return std::move(out_);
        if(!f.placed(object_)||!f.provider||!f.provider->observed()||!f.lowir||!f.lowir->observed()||
           ranges_.size()!=1||f.caller_name.empty()||
           f.caller_name==f.provider->name()||f.caller_object==f.target_object||
           !f.target_object||f.target_object>=object_.symbols.size()||
           !object_.assembly_symbols.empty()||division_symbols_||tls_||allocation_) {
            reject("parser forwarder lacks unique checked entry and strong import");return std::move(out_);
        }
        const auto& r=ranges_.front();
        const auto& sec=object_.sections[r.section];
        const auto& s=object_.symbols[r.object_symbol];
        const auto& t=object_.symbols[f.target_object];
        if(r.object_symbol!=f.caller_object||r.lowir_symbol!=f.lowir->caller||
           r.transfers.owner!=r.lowir_symbol||r.transfers.calls.size()!=1||
           r.transfers.arithmetic||!r.transfers.pairs.empty()||r.offset||r.size!=sec.size||
           sec.group!=kNoGroup||sec.relocations.size()!=1||
           s.binding!=Binding::Global||s.visibility!=Visibility::Default||s.alternate_entry||
           t.type!=SymbolType::Function||t.binding!=Binding::Global||t.section!=kUndefinedSection||
           t.visibility!=Visibility::Default||t.size||t.value||t.alternate_entry||
           f.provider->name()!=object_.symbol_name(f.target_object)||
           f.caller_name!=object_.symbol_name(f.caller_object)) {
            reject("parser forwarder function or import differs",r.object_symbol);return std::move(out_);
        }
        // Line-only debug info has five section locals and eleven
        // relocations. They are never eligible to satisfy a code edge.
        uint32_t metadata[5]{},local[5]{};
        const char* names[]={".debug_line",".debug_info",".debug_str",".debug_abbrev",".debug_ranges"};
        unsigned debug=0;
        for(uint32_t j=1;j<object_.sections.size();++j) {
            const auto& section=object_.sections[j];
            if(section.kind==SectionKind::Metadata) {
                const std::string name=object_.string(section.name);
                unsigned k=0;
                while(k<5&&name!=names[k])++k;
                if(k==5||metadata[k]||section.group!=kNoGroup||section.align!=1||!section.size) {
                    reject("unexpected forwarding metadata section");return std::move(out_);
                }
                metadata[k]=j;++debug;
            } else if(j!=r.section&&!section.relocations.empty()) {
                reject("unaccounted forwarding relocation");return std::move(out_);
            }
            if(j!=r.section&&section.kind==SectionKind::Text) {
                reject("additional parser forwarder code section");return std::move(out_);
            }
        }
        for(uint32_t j=1;j<object_.symbols.size();++j) {
            if(j==r.object_symbol||j==f.target_object)continue;
            const auto& other=object_.symbols[j];
            if(other.type==SymbolType::Section&&other.section&&other.binding==Binding::Local&&
               !other.name&&!other.value&&!other.size&&!other.alternate_entry&&other.visibility==Visibility::Default) {
                unsigned k=0;
                while(k<5&&other.section!=metadata[k])++k;
                if(k<5&&!local[k]) {local[k]=j;continue;}
            }
            if(other.type!=SymbolType::Object||!other.section||other.section>=object_.sections.size()||
               object_.sections[other.section].kind!=SectionKind::Rodata||
               (other.binding!=Binding::Local&&other.binding!=Binding::Weak)||
               f.caller_name==object_.symbol_name(j)||f.provider->name()==object_.symbol_name(j)) {
                reject("parser forwarder received another import, alias or unowned definition",j);
                return std::move(out_);
            }
        }
        const auto debug_valid=[&]() {
            if(!debug)return out_.relocation_checks==1;
            if(debug!=5||out_.relocation_checks!=12)return false;
            for(auto id:local)if(!id)return false;
            const auto& line=object_.sections[metadata[0]].relocations;
            const auto& info=object_.sections[metadata[1]].relocations;
            const auto& ranges=object_.sections[metadata[4]].relocations;
            if(line.size()!=1||info.size()!=8||ranges.size()!=2||
               line[0].symbol!=r.object_symbol||line[0].type!=R_X86_64_64||line[0].addend)return false;
            const uint32_t targets[]={local[3],local[2],local[2],local[0],local[4],local[2],local[2],r.object_symbol};
            const uint32_t positions[]={6,12,16,22,26,39,43,47};
            for(unsigned k=0;k<8;++k)
                if(info[k].symbol!=targets[k]||info[k].offset!=positions[k]||
                   info[k].type!=(k==7?R_X86_64_64:R_X86_64_32)||
                   (targets[k]!=local[2]&&info[k].addend))return false;
            for(unsigned k=0;k<2;++k)
                if(ranges[k].symbol!=r.object_symbol||ranges[k].type!=R_X86_64_64||
                   ranges[k].offset!=8*k||ranges[k].addend!=int64_t(k*r.size))return false;
            return true;
        };
        if(!debug_valid()) {
            reject("forwarding debug references differ from the one retained definition");return std::move(out_);
        }
        // Read canonical frame entry, rel32 call, and frame exit. The
        // call is the sole instruction allowed to touch either argument
        // or produce RAX. The frame push aligns the stack for the callee.
        const auto& call=r.transfers.calls.front();
        const auto& reloc=sec.relocations.front();
        uint64_t at=0;
        const auto op=[&](unsigned byte,Transfer kind) {
            Decoded decoded;
            if(at>=r.size||sec.bytes[at]!=byte||!Decoder(sec.bytes,at,r.size,false).run(decoded)||
               decoded.transfer!=kind)return false;
            if(kind==Transfer::Call&&(decoded.relative||decoded.displacement_width!=4||
               decoded.displacement!=reloc.offset))return false;
            at=decoded.next;++out_.instructions;return true;
        };
        if(call.instruction||call.target!=f.lowir->target||call.tail||
           call.object_symbol!=f.target_object||call.lowir_instruction!=f.lowir->call||
           reloc.type!=R_X86_64_PLT32||reloc.addend!=-4||reloc.symbol!=f.target_object||
           !op(0x50+RBP,Transfer::None)||!op(0x48,Transfer::None)||
           at!=4||sec.bytes[2]!=0x89||sec.bytes[3]!=(0xc0|(RSP<<3)|RBP)||
           !op(0xe8,Transfer::Call)||!op(0x58+RBP,Transfer::None)||!op(0xc3,Transfer::Return)||
           at!=r.size) {
            reject("parser forwarder no longer directly preserves arguments and return",r.object_symbol,at);
            return std::move(out_);
        }
        out_.functions=1;out_.code_bytes=at;out_.branch_checks=1;
        out_.transfer_plan_checks=1;out_.direct_transfer_checks=1;
        return std::move(out_);
    }
