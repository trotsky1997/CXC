// SPDX-License-Identifier: Apache-2.0
#include "sema/semantic_unit.h"
#include "sema/entity_records.h"
#include "syntax/ast.h"
#include <cassert>
int main(){
    sema::UnexpectedConstraintObservations o;
    sema::ClassEntity c{},alt{},other{};
    sema::VariableEntity v{},different{};
    sema::Type a{},alias{},b{};a.canonical=&a;alias.canonical=&a;b.canonical=&b;
    syntax::ClassSpecifier p{},q{};
    syntax::StaticAssertDecl x{},y{};
    sema::UnexpectedConstraintObservation ob;
    ob.owner=&c;ob.pattern=&p;ob.copy=&q;ob.original=&x;ob.concrete=&y;
    ob.alternative=&alt;ob.selected=&v;ob.argument=&a;ob.result=&b;ob.bits=1;
    ob.new_demands=1;ob.complete_suffix=true;ob.suffix={&v};
    o.remember(ob);assert(o.rows().size()==1&&o.rows()[0].selected==&v&&o.rows()[0].suffix[0]==&v);
    ob.argument=&alias;o.remember(ob);assert(o.rows()[0].owner==&c&&o.rows()[0].argument==&a);
    ob.suffix={&different};o.remember(ob);assert(!o.rows()[0].owner);
    ob.suffix={&v};o.remember(ob);assert(!o.rows()[0].owner);
    ob.owner=&other;ob.new_demands=0;ob.suffix.clear();ob.prior_demands=1;ob.prior_storage_read=true;
    o.remember(ob);assert(o.rows().size()==2&&o.rows()[1].prior_demands==1&&o.rows()[1].prior_storage_read);
    ob.owner=&c;ob.complete_suffix=false;ob.new_demands=5;o.remember(ob);assert(!o.rows()[0].owner);
    sema::UnexpectedConstraintObservations bad;
    ob.complete_suffix=true;bad.remember(ob);assert(bad.rows().empty());
    ob.new_demands=1;ob.suffix={&v};ob.bits=0;bad.remember(ob);assert(bad.rows().empty());
    ob.bits=1;ob.original=&y;bad.remember(ob);assert(bad.rows().empty());
    ob.original=&x;ob.owner=&other;ob.prior_demands=0;ob.prior_storage_read=false;
    ob.consumed=1;ob.consumed_member=&v;
    bad.remember(ob);assert(bad.rows().size()==1&&bad.rows()[0].consumed==1&&bad.rows()[0].suffix[0]==&v);
    sema::UnexpectedConstraintObservations reject;
    ob.prior_demands=1;reject.remember(ob);assert(reject.rows().empty());
    ob.prior_demands=0;ob.prior_storage_read=true;reject.remember(ob);assert(reject.rows().empty());
    ob.prior_storage_read=false;ob.consumed_member=&different;reject.remember(ob);assert(reject.rows().empty());
}
