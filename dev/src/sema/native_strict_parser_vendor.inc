// SPDX-License-Identifier: Apache-2.0
// A successful prefix binds the initial offset to the same counted input.
// Both later index operations have their own dominating strict upper bound.
// The only back edge increments a cursor then known to be less than size.
    bool parser_guard(const ParserFrame& f,const Expr* e,bool loop) {
        const auto* both=parser_binary(e,PK::OP_LAND);
        const auto* limit=both?parser_binary(both->left,PK::OP_LT):nullptr;
        if(!limit||!parser_size(limit->left,f.cursor)||!parser_size(limit->right,f.size))return false;
        const auto* eq=parser_binary(both->right,loop?PK::OP_NE:PK::OP_EQ);
        uint32_t separator=UINT32_MAX;
        if(!eq||!parser_byte(eq->left,f.bytes,f.cursor)||!parser_character(eq->right,separator))return false;
        if(loop)parser_.separator=separator;
        return separator==parser_.separator;
    }
    bool parser_scan(const ParserFrame& f,const Stmt* s) {
        const auto* loop=parser_loop(s);
        if(!loop||!parser_guard(f,loop->condition.expression,true))return false;
        const auto* body=search_block(loop->body,2);
        const auto* test=body?search_if(body->items[0]):nullptr;
        if(!test||!parser_test(f,test->condition.expression,PP::VendorLoop,PO::Vendor,false,true))return false;
        const auto* block=search_block(test->then_branch,2);
        const auto* stop=block?search_if(block->items[0]):nullptr;
        const auto* eq=stop?parser_binary(stop->condition.expression,PK::OP_NE):nullptr;
        if(!eq||!parser_size(eq->left,f.cursor)||!parser_size(eq->right,f.start)||
           !parser_bool(inert_return(stop->then_branch),false)||
           !block->items[1]||block->items[1]->kind!=StmtKind::Break||
           !parser_increment(body->items[1],f.cursor))return false;
        return true;
    }
    bool parser_vendor(ParserFrame f,const Stmt* s) {
        const auto* branch=search_if(s);
        const auto* body=branch?search_block(branch->then_branch,6):nullptr;
        if(!body||!parser_test(f,parser_not(branch->condition.expression),PP::Kernel,PO::Zero,true,true))
            return false;
        const auto& items=body->items;
        const auto* guard=search_if(items[0]);
        if(!guard||!parser_test(f,parser_not(guard->condition.expression),PP::VendorPrefix,PO::Zero,false,true)||
           !parser_bool(inert_return(guard->then_branch),false))return false;
        const Expr* value=nullptr;
        f.start=parser_local(parser_entry_,items[1],PA::Size,true,value);
        if(!f.start||!parser_length(value,parser_.tests.back().key,true))return false;
        parser_.vendor_start=static_cast<uint32_t>(parser_.tests.back().key.size());
        f.cursor=parser_local(parser_entry_,items[2],PA::Size,false,value);
        if(!f.cursor||!parser_size(value,f.start,true)||!parser_scan(f,items[3]))return false;
        const auto* next=search_if(items[4]);
        if(!next||!parser_guard(f,next->condition.expression,false)||
           !parser_increment(next->then_branch,f.cursor))return false;
        const auto* tail=search_if(items[5]);
        const auto* pair=tail?parser_binary(tail->condition.expression,PK::OP_LAND):nullptr;
        if(!pair||!parser_test(f,parser_not(pair->left),PP::VendorTail,PO::Vendor,true,false)||
           !parser_test(f,parser_not(pair->right),PP::VendorTail,PO::Vendor,false,true)||
           !parser_bool(inert_return(tail->then_branch),false))return false;
        return true;
    }
