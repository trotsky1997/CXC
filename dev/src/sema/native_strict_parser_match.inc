// SPDX-License-Identifier: Apache-2.0
// The caller pairs a counted payload with a statically terminated key.
// start may be arbitrary. The first guard makes the subtraction exact.
// At the loop header i <= size-start and i <= key length. Only the
// fallthrough of both short-circuit guards can read bytes[start+i] or
// advance i. The key (at most 255 bytes plus its terminator) bounds work.
    bool parser_remaining(const Expr* e,const ParserFrame& f) {
        const auto* eq=parser_binary(e,PK::OP_EQ);
        const auto* diff=eq?parser_binary(eq->right,PK::OP_MINUS,PA::Size):nullptr;
        return diff&&parser_size(eq->left,f.cursor)&&parser_size(diff->left,f.size)&&parser_size(diff->right,f.start);
    }
    const ConditionalLoopStmt* parser_loop(const Stmt* s) {
        if(!s||s->kind!=StmtKind::While||s->selection_init||!step(s->location))return nullptr;
        const auto* w=static_cast<const ConditionalLoopStmt*>(s);
        return w->condition.declaration?nullptr:w;
    }
    bool parser_match_body() {
        const Entity* args[5]{};
        if(!parser_signature(parser_helper_decl_,parser_helper_,true,args))return false;
        ParserFrame f{args[0],args[1],args[2],args[3],args[4]};
        const auto& items=parser_helper_->body->body->items;
        if(items.size!=4)return false;
        const auto* guard=search_if(items[0]);
        const auto* check=guard?parser_binary(guard->condition.expression,PK::OP_GT):nullptr;
        if(!check||!parser_size(check->left,f.start)||!parser_size(check->right,f.size)||
           !parser_bool(inert_return(guard->then_branch),false))return false;
        const Expr* init=nullptr;
        f.cursor=parser_local(parser_helper_,items[1],PA::Size,false,init);
        if(!f.cursor||!query_number(query_switch_,init,0,PA::Size,true))return false;
        const auto* loop=parser_loop(items[2]);
        const auto* ne=loop?parser_binary(loop->condition.expression,PK::OP_NE):nullptr;
        uint32_t end=UINT32_MAX;
        if(!ne||!parser_byte(ne->left,f.key,f.cursor)||!parser_character(ne->right,end)||end!=0)return false;
        const auto* block=search_block(loop->body,2);
        const auto* stop=block?search_if(block->items[0]):nullptr;
        const auto* either=stop?parser_binary(stop->condition.expression,PK::OP_LOR):nullptr;
        if(!either||!parser_remaining(either->left,f))return false;
        const auto* mismatch=parser_binary(either->right,PK::OP_NE);
        if(!mismatch||!parser_byte(mismatch->left,f.bytes,f.cursor,f.start)||
           !parser_byte(mismatch->right,f.key,f.cursor)||!parser_bool(inert_return(stop->then_branch),false)||
           !parser_increment(block->items[1],f.cursor))return false;
        const auto* result=parser_binary(inert_return(items[3]),PK::OP_LOR,PA::Bool,true);
        if(!result||!query_name(query_switch_,parser_not(result->left),f.exact,PA::Bool,PA::Bool)||
           !parser_remaining(result->right,f))return false;
        parser_.matches=parser_helper_;
        return true;
    }
