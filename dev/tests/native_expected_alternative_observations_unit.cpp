// SPDX-License-Identifier: Apache-2.0
#include "sema/semantic_unit.h"
#include "sema/entity_records.h"
#include "syntax/ast.h"
#include <cassert>
int main(){
    sema::ExpectedAlternativeObservations o;
    sema::ClassEntity c{},other{};sema::VariableEntity v{},prior{},next{};
    sema::Type a{},alias{},boolean{};a.canonical=&a;alias.canonical=&a;boolean.canonical=&boolean;
    syntax::ClassSpecifier p{},q{},r{};syntax::StaticAssertDecl x{},y{},z{};
    syntax::Expr size{},bound{},id{},other_id{};
    assert(!o.assertion(&y)&&!o.copy(&c)&&!o.layout(&size)&&!o.value(&v));
    o.remember_copy(&c,&p,&q);assert(o.copy(&c)->concrete==&q);
    o.remember_copy(&c,&p,&q);assert(o.copy(&c)->pattern==&p);
    o.remember_copy(&c,&p,&r);assert(!o.copy(&c));o.remember_copy(&c,&p,&q);assert(!o.copy(&c));
    o.remember_copy(&other,&p,&r);assert(o.copy(&other)->concrete==&r);
    o.remember_assert(&y,&c,&x,&y,&boolean,1,2,&prior,&next);
    assert(o.assertion(&y)->new_demands==2&&o.assertion(&y)->first==&prior&&o.assertion(&y)->second==&next);
    o.remember_assert(&y,&c,&x,&y,&boolean,1,2,&prior,&next);assert(o.assertion(&y)->original==&x);
    o.remember_assert(&y,&other,&x,&y,&boolean,1,2,&prior,&next);assert(!o.assertion(&y));
    o.remember_assert(&y,&c,&x,&y,&boolean,1,2,&prior,&next);assert(!o.assertion(&y));
    o.remember_assert(&z,&c,&x,&z,&boolean,1,0,nullptr,nullptr);assert(o.assertion(&z)->bits==1);
    o.remember_layout(&size,&c,&a,&boolean,8);assert(o.layout(&size)->operand==&a);
    o.remember_layout(&size,&c,&alias,&boolean,8);assert(o.layout(&size)->operand==&a);
    o.remember_layout(&size,&c,&alias,&boolean,16);assert(!o.layout(&size));
    o.remember_layout(&size,&c,&a,&boolean,8);assert(!o.layout(&size));
    o.remember_value(&v,&bound,&id,2,1,&v,&v);assert(o.value(&v)->last==&v);
    o.remember_value(&v,&bound,&id,2,1,&v,&v);assert(o.value(&v)->new_demands==1);
    o.remember_value(&v,&bound,&other_id,2,1,&v,&v);assert(!o.value(&v));
    o.remember_value(&v,&bound,&id,2,1,&v,&v);assert(!o.value(&v));
    sema::ExpectedAlternativeObservations consumed;
    consumed.remember_assert(&y,&c,&x,&y,&boolean,1,0,nullptr,nullptr,2,&prior,&next);
    assert(consumed.assertion(&y)->consumed==2&&consumed.assertion(&y)->consumed_first==&prior&&consumed.assertion(&y)->new_demands==0);
    consumed.remember_assert(&y,&c,&x,&y,&boolean,1,0,nullptr,nullptr,1,&prior,nullptr);
    assert(!consumed.assertion(&y));
    consumed.remember_assert(&z,&c,&x,&z,&boolean,1,0,nullptr,nullptr,2,&prior,&prior);assert(!consumed.assertion(&z));
    consumed.remember_value(&v,&bound,&id,2,0,nullptr,nullptr,1,&v);
    assert(consumed.value(&v)->consumed==1&&consumed.value(&v)->consumed_member==&v&&consumed.value(&v)->new_demands==0);
    consumed.remember_value(&v,&bound,&id,2,0,nullptr,nullptr,0,nullptr);assert(!consumed.value(&v));
    consumed.remember_value(&prior,&bound,&id,2,0,nullptr,nullptr,1,&v);assert(!consumed.value(&prior));
}
