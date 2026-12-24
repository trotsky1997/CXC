// SPDX-License-Identifier: Apache-2.0
#include "../src/interpreter/repl.hpp"
#include <cassert>

using namespace cxc::interpret;

int main() {
    Session session;
    assert(session.set_script_arguments({"input.repl","a b",""}));
    auto count=session.submit("argc");
    assert(count && count->has_value && signed_value(count->value)==3);
    auto arg=session.submit("argv[1]");
    assert(arg && arg->text && arg->text->bytes()=="a b");
    auto combined=session.submit("argv[1] + argv[2]");
    assert(combined && combined->text && combined->text->bytes()=="a b");
    auto size=session.submit("argv[1].size()");
    assert(size && size->has_value && signed_value(size->value)==3);
    auto character=session.submit("argv[0][0]");
    assert(character && character->has_value && signed_value(character->value)=='i');
    auto lazy=session.submit("false && argv[100].size()");
    assert(lazy && lazy->has_value && !truth(lazy->value));
    auto outside=session.submit("argv[-1]");
    assert(!outside && outside.error.code==ErrorCode::bounds);
    assert(!session.submit("argc = 0;"));
    assert(!session.submit("string argv = \"other\";"));
    session.reset();
    count=session.submit("argc");
    assert(count && signed_value(count->value)==3);
    arg=session.submit("argv[2]");
    assert(arg && arg->text && arg->text->size()==0);
    return 0;
}
