// SPDX-License-Identifier: Apache-2.0
// The input reference, its captured pointer and its extent are a single
// borrow. There are no escaping references or intervening writes.
    bool parser_body() {
        auto& p=parser_;
        if(!parser_entry_||!parser_helper_||summaries_||grouped_observation_||allocation_role_||
           analyzer_.c_source()||unexpected_enrolled_||expected_provider_witness_||!text_owner_.verified||
           !query_switch_.f||forward_query_.forward||parser_entry_->owner!=parser_helper_->owner||
           !parser_match_body()||!parser_words())return false;
        const Entity* args[2]{};
        if(!parser_signature(parser_entry_decl_,parser_entry_,false,args))return false;
        p.parse=parser_entry_;p.input=args[0];p.output=args[1];
        p.readers[0]=text_owner_.methods[42];
        p.readers[1]=text_owner_.methods[44];
        p.readers[2]=text_owner_.services[StringPlan::StoreReadData];
        p.readers[3]=text_owner_.services[StringPlan::StoreSize];
        const auto& items=p.parse->body->body->items;
        if(items.size<9||items.size>72)return false;
        ParserFrame f;
        const Expr* x=nullptr;
        f.bytes=parser_local(p.parse,items[0],PA::Read,false,x);
        if(!f.bytes||!parser_receiver(x,0))return false;
        f.size=parser_local(p.parse,items[1],PA::Size,true,x);
        if(!f.size||!parser_receiver(x,1))return false;
        f.prefix=parser_local(p.parse,items[2],PA::Size,false,x);
        if(!f.prefix||!query_number(query_switch_,x,0,PA::Size,true)||
           !parser_prefix(f,items[3])||!parser_group(f,items[4],true))return false;
        for(unsigned i=5;i+3<items.size;++i)
            if(!parser_group(f,items[i],false))return false;
        if(!parser_vendor(f,items[items.size-3])||
           !parser_result(items[items.size-2],items[items.size-1],p.linux_result))return false;
        return true;
    }
    // Every edge into the parser, the internal matcher or the spelling
    // switch is accounted for by a concrete expression. Deduplicating
    // the demand list cannot hide a second call or an address escape.
    bool parser_edges() {
        auto& p=parser_;
        const auto* uses=analyzer_.native_function_uses();
        if(!p.parse||!uses||uses->size()>budget_||p.parse->demand_node||p.parse->odr_use_observations||
           p.parse->definition_demanded||p.parse->demand_mark||p.parse->used||p.tests.empty()||
           p.tests.size()>=UINT8_MAX||p.tests.size()!=p.matches->odr_use_observations)return false;
        budget_-=uses->size();
        std::unordered_map<const Expr*,const FunctionEntity*> calls;
        for(unsigned i=0;i<2;++i) {
            if(!p.calls[i]||!p.readers[i]||!p.readers[i+2]||!calls.emplace(p.calls[i],p.readers[i]).second)
                return false;
            const auto* e=string_reader(p.readers[i],text_owner_.narrow);
            if(!e||writer_selected(e)!=p.readers[i+2]||!text_owner_.expressions.contains(e))return false;
            p.calls[i+2]=e;
        }
        unsigned words=0,projected=0;
        for(const auto& test:p.tests) {
            if(!test.call||!calls.emplace(test.call,p.matches).second)return false;
            if(test.spelling) {
                if(!calls.emplace(test.spelling,p.spelling).second)return false;
                ++words;
            }
        }
        if(!words||words!=p.spelling->odr_use_observations)return false;
        for(const auto& use:*uses) {
            const auto* g=use.target;
            const auto* f=use.caller;
            if(!g||g==p.parse||f==p.matches||f==p.spelling||f==p.readers[2]||f==p.readers[3])return false;
            if(f==p.parse) {
                const auto it=calls.find(use.expression);
                if(!use.call||it==calls.end()||it->second!=g)return false;
                calls.erase(it);
            }else if(g==p.matches||g==p.spelling) {return false;}
            else if(f==p.readers[0]||f==p.readers[1]) {
                const unsigned i=unsigned(f==p.readers[1]);
                if(!use.call||g!=p.readers[i+2]||use.expression!=p.calls[i+2]||(projected&(1u<<i)))return false;
                projected|=1u<<i;
            }
        }
        if(!calls.empty()||projected!=3)return false;
        ViewSet roots{p.matches,p.spelling,p.readers[0],p.readers[1]},seen;
        for(auto* n=graph_.root_demands;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function)return false;
            const auto* g=n->function;
            if(g==p.parse||g==p.readers[2]||g==p.readers[3])return false;
            if(!roots.contains(g))continue;
            if(!n->call||n!=g->demand_node||!g->demand_mark||g->used||g->definition_demanded||
               !seen.insert(g).second)return false;
        }
        return seen.size()==4;
    }
    bool parser_active_=false;
    bool parser_read_edge(const Analyzer::NativeFunctionUse& e) const {
        if(!parser_active_||!e.call||e.caller!=parser_.parse)return false;
        for(unsigned i=0;i<2;++i)
            if(e.target==parser_.readers[i]&&e.expression==parser_.calls[i])return true;
        return false;
    }
    bool prepare_parser() {
        if(!parser_entry_)return true;
        if(!out_.findings.empty()||!parser_body()||!parser_edges()||
           !string_readonly_request(parser_.input->type))return false;
        parser_active_=true;
        return true;
    }
    bool parser_finish() {
        auto& p=parser_;
        if(!parser_active_)return !parser_entry_;
        const auto* l=string_readonly_layout(p.input->type);
        if(!l||!l->owner||!l->storage||l->readers!=1||l->embedded||
           !out_.findings.empty()||out_.functions!=2||out_.checked_functions.size()!=2||
           out_.checked_functions[0]!=p.matches||out_.checked_functions[1]!=p.parse||
           out_.runtime_call_checks||out_.runtime_function_checks!=2)return false;
        p.bytes=static_cast<uint32_t>(l->owner->size);
        p.alignment=static_cast<uint32_t>(l->owner->alignment);
        p.storage_offset=static_cast<uint32_t>(l->storage->data_member->offset/8);
        p.data_offset=static_cast<uint32_t>(l->fields[StringLayout::Bytes]->data_member->offset/8);
        p.size_offset=static_cast<uint32_t>(l->fields[StringLayout::Size]->data_member->offset/8);
        p.empty_offset=static_cast<uint32_t>(l->fields[StringLayout::Empty]->data_member->offset/8);
        // Only the five independently checked definitions leave the
        // non-emission sets. Keep all remaining absences mandatory.
        const auto transfer=[&](std::vector<const FunctionEntity*>& family,const FunctionEntity* f) {
            auto it=family.end();
            for(auto i=family.begin();i!=family.end();++i) {
                if(!step(UINT32_MAX))return false;
                if(*i!=f)continue;
                if(it!=family.end())return false;
                it=i;
            }
            if(it==family.end()||!explicit_abi_supported(f))return false;
            family.erase(it);
            out_.checked_functions.push_back(f);
            ++out_.runtime_function_checks;
            ++out_.functions;
            if(f->nothrow)++out_.noexcept_function_checks;
            return true;
        };
        if(!transfer(out_.dormant_string_functions,p.readers[0])||
           !transfer(out_.dormant_string_functions,p.readers[1])||
           !transfer(out_.dormant_text_functions,p.spelling)||
           !transfer(out_.inline_owner_functions,p.readers[2])||
           !transfer(out_.inline_owner_functions,p.readers[3]))return false;
        out_.runtime_call_checks=4+p.tests.size()+p.spelling->odr_use_observations;
        out_.parser=std::move(p);
        return true;
    }
