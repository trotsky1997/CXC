// SPDX-License-Identifier: Apache-2.0
#include "sema/semantic_unit.h"
#include "sema/entity_records.h"
#include "syntax/ast.h"
#include <cassert>
int main() {
    sema::ExpectedPrimaryConstraintObservations o;
    sema::ClassEntity owner{},alt{},other_alt{};
    sema::VariableEntity v{},e{},other{};
    sema::Type a{},alias{},b{},et{};a.canonical=&a;alias.canonical=&a;b.canonical=&b;et.canonical=&et;
    syntax::ClassSpecifier p{},q{};
    syntax::StaticAssertDecl v0{},v1{},e0{},e1{};
    sema::ExpectedPrimaryConstraintObservation row;
    row.owner=&owner;row.pattern=&p;row.copy=&q;row.original=&v0;row.concrete=&v1;
    row.alternative=&alt;row.selected=&v;row.argument=&a;row.result=&b;row.bits=1;
    row.new_demands=1;row.complete_suffix=true;row.suffix={&v};row.demand_begin=2;
    o.remember(row);assert(o.rows().size()==1&&o.find(&v1)&&o.find(&v1)->demand_begin==2);
    row.argument=&alias;o.remember(row);assert(o.find(&v1)&&o.find(&v1)->argument==&a);
    auto second=row;second.original=&e0;second.concrete=&e1;second.ordinal=1;
    second.alternative=&other_alt;second.selected=&e;second.argument=&et;second.suffix={&e};second.demand_begin=3;
    o.remember(second);assert(o.rows().size()==2&&o.find(&e1)&&o.find(&e1)->ordinal==1);
    auto conflict=row;conflict.demand_begin=1;o.remember(conflict);assert(!o.find(&v1)&&o.find(&e1));
    o.remember(row);assert(!o.find(&v1)); // tombstone cannot be restored
    second.suffix={&other};o.remember(second);assert(!o.find(&e1));
    sema::ExpectedPrimaryConstraintObservations invalid;
    row.ordinal=2;invalid.remember(row);assert(invalid.rows().empty());
    row.ordinal=0;row.bits=0;invalid.remember(row);assert(invalid.rows().empty());
    row.bits=1;row.new_demands=2;invalid.remember(row);assert(invalid.rows().empty());
    row.new_demands=1;row.complete_suffix=false;invalid.remember(row);assert(invalid.rows().empty());
    row.new_demands=0;row.complete_suffix=true;row.suffix.clear();row.prior_demands=1;row.prior_storage_read=true;
    invalid.remember(row);assert(invalid.find(&v1)&&invalid.find(&v1)->prior_demands==1);
    // Consumption records raw suffix and the exact selected identity.
    sema::ExpectedPrimaryConstraintObservations consumed;
    row.prior_demands=0;row.prior_storage_read=false;row.new_demands=2;row.suffix={&other,&v};
    assert(row.selected_index()==1);
    row.suffix={&v,&other};assert(row.selected_index()==0);
    row.suffix={&v,&v};assert(row.selected_index()==2);
    row.suffix={&other,&v};row.prior_demands=1;assert(row.selected_index()==2);
    row.prior_demands=0;row.prior_storage_read=true;assert(row.selected_index()==2);
    row.prior_storage_read=false;row.consumed=1;row.consumed_member=&other;
    consumed.remember(row);assert(!consumed.has_site(&v1));
    row.consumed_member=&v;consumed.remember(row);
    assert(consumed.has_site(&v1)&&consumed.find(&v1)->suffix[0]==&other&&consumed.find(&v1)->consumed==1);
    row.consumed=0;row.consumed_member=nullptr;consumed.remember(row);
    assert(consumed.has_site(&v1)&&!consumed.find(&v1)); // conflict tombstone
    // An actual later prior observation links the concrete origin site;
    // a conflicting link in a duplicate row is a tombstone, not a choice.
    sema::UnexpectedConstraintObservations later;
    sema::UnexpectedConstraintObservation u;
    u.owner=&owner;u.pattern=&p;u.copy=&q;u.original=&v0;u.concrete=&v1;u.alternative=&alt;
    u.selected=&v;u.argument=&a;u.result=&b;u.bits=1;u.prior_demands=1;u.complete_suffix=true;
    u.prior_expected_primary=&e1;later.remember(u);assert(later.rows()[0].prior_expected_primary==&e1);
    u.prior_expected_primary=&v1;later.remember(u);assert(!later.rows()[0].owner);
}
