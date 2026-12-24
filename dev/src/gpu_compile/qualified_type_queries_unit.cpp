#include "qualified_type_queries.hpp"
#include <cassert>
#include <vector>

namespace {
using namespace cxc::gpu_compile;
using Q = TypeQualifier;
using R = ReferenceKind;
using K = QualifiedQueryKind;
using S = QualifiedQueryState;

QualifiedType make_type(Q base_cv, std::vector<Q> pointers = {},
                        R reference = R::none, std::uint64_t base = 1) {
    QualifiedType t;
    t.base = base;
    t.base_qualifiers = base_cv;
    t.pointer_qualifiers = pointers;
    t.reference = reference;
    return t;
}

void expect(QualifiedType const& source, QualifiedType const& target,
            K kind, bool compatible) {
    const QualifiedTypeResult result = query_qualified_type({source, target, kind});
    assert(result.state == S::ok);
    assert(result.compatible == compatible);
}

void test_qualified_types() {
    const Q n = Q::none;
    const Q c = Q::const_qualified;
    const Q v = Q::volatile_qualified;
    const Q cv = Q::const_volatile;
    const QualifiedType plain = make_type(n);
    const QualifiedType constant = make_type(c);
    expect(plain, plain, K::type_equality, true);
    expect(plain, constant, K::type_equality, false);
    expect(plain, constant, K::qualification_conversion, true);
    expect(constant, plain, K::qualification_conversion, true);
    expect(plain, make_type(n, {}, R::none, 2), K::qualification_conversion, false);

    const QualifiedType ptr = make_type(n, {n});
    const QualifiedType ptr_const = make_type(n, {c});
    const QualifiedType const_ptr = make_type(c, {n});
    const QualifiedType volatile_ptr = make_type(v, {n});
    expect(ptr, ptr_const, K::type_equality, false);
    expect(ptr_const, ptr, K::qualification_conversion, true);
    expect(ptr, const_ptr, K::qualification_conversion, true);
    expect(const_ptr, ptr, K::qualification_conversion, false);
    expect(const_ptr, volatile_ptr, K::qualification_conversion, false);
    expect(volatile_ptr, make_type(cv, {n}), K::qualification_conversion, true);
    expect(ptr, plain, K::qualification_conversion, false);

    const QualifiedType pp = make_type(n, {n, n});
    expect(pp, make_type(c, {n, n}), K::qualification_conversion, false);
    expect(pp, make_type(c, {c, n}), K::qualification_conversion, true);
    expect(pp, make_type(n, {c, n}), K::qualification_conversion, true);
    expect(make_type(c, {c, n}), pp, K::qualification_conversion, false);
    const QualifiedType ppp = make_type(n, {n, n, n});
    expect(ppp, make_type(c, {c, n, n}), K::qualification_conversion, false);
    expect(ppp, make_type(c, {c, c, n}), K::qualification_conversion, true);

    const QualifiedType lref = make_type(n, {}, R::lvalue);
    const QualifiedType clref = make_type(c, {}, R::lvalue);
    expect(lref, clref, K::qualification_conversion, true);
    expect(clref, lref, K::qualification_conversion, false);
    expect(lref, make_type(n, {}, R::rvalue), K::qualification_conversion, false);
    expect(lref, plain, K::type_equality, false);
    expect(make_type(n, {n}, R::lvalue), make_type(n, {c}, R::lvalue),
           K::qualification_conversion, true);
    expect(make_type(n, {c}, R::lvalue), make_type(n, {n}, R::lvalue),
           K::qualification_conversion, false);
    expect(make_type(n, {n}, R::lvalue), make_type(c, {c}, R::lvalue),
           K::qualification_conversion, true);
    expect(make_type(n, {n}, R::lvalue), make_type(c, {n}, R::lvalue),
           K::qualification_conversion, false);
}

void test_states_and_batches() {
    const QualifiedType good = make_type(Q::none);
    QualifiedType unknown;
    QualifiedType complex = good;
    complex.form = QualifiedTypeForm::complex;
    QualifiedType bad_cv = good;
    bad_cv.pointer_qualifiers.push_back(static_cast<Q>(4));
    QualifiedType bad_base_cv = good;
    bad_base_cv.base_qualifiers = static_cast<Q>(255);
    QualifiedType bad_ref = good;
    bad_ref.reference = static_cast<R>(255);
    const std::vector<QualifiedTypeQuery> queries = {
        {good, good, K::type_equality},
        {good, unknown, K::type_equality},
        {complex, good, K::qualification_conversion},
        {good, bad_cv, K::qualification_conversion},
        {bad_base_cv, good, K::type_equality},
        {good, bad_ref, K::type_equality},
        {good, good, static_cast<K>(255)},
        {good, make_type(Q::none, {}, R::none, 2), K::type_equality}
    };
    const auto result = qualified_type_queries_cpu(queries);
    assert(result);
    assert(result.used == Device::cpu);
    assert(result.value.size() == queries.size());
    const S expected[] = {S::ok, S::unknown_type, S::unsupported_form,
        S::invalid_qualifiers, S::invalid_qualifiers, S::invalid_reference,
        S::invalid_query, S::ok};
    for (std::size_t i = 0; i < queries.size(); ++i) {
        assert(result.value[i].state == expected[i]);
        assert(result.value[i].compatible == (i == 0));
        const auto single = query_qualified_type(queries[i]);
        assert(single.state == result.value[i].state);
        assert(single.compatible == result.value[i].compatible);
    }
    const auto empty = qualified_type_queries_cpu({});
    assert(empty && empty.used == Device::cpu && empty.value.empty());
}
} // namespace

int main() {
    test_qualified_types();
    test_states_and_batches();
    return 0;
}
