#include "lowir_phi_parallel_copy.hpp"

#include <cassert>
#include <cstddef>
#include <map>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

// Execute the abstract plan against distinct initial values and compare
// with the simultaneous assignment described by the dependencies.
void check_temporary_assignments(const std::vector<PhiCopyDependency>& dependencies,
                                 std::map<lowir::TempId, int> initial)
{
    const auto plan = order_phi_copies(dependencies);
    assert(plan);
    auto expected = initial;
    for (const auto& dependency : dependencies) {
        assert(dependency.source_temporary);
        expected.at(dependency.destination) = initial.at(*dependency.source_temporary);
    }
    std::vector<int> scratch(plan.scratch_count);
    for (const auto& copy : plan.copies) {
        switch (copy.kind) {
        case PhiCopyKind::Transfer:
            initial.at(copy.destination) = initial.at(*dependencies.at(copy.transfer_index).source_temporary);
            break;
        case PhiCopyKind::SaveTemporary:
            scratch.at(copy.scratch) = initial.at(copy.source_temporary);
            break;
        case PhiCopyKind::FromScratch:
            initial.at(copy.destination) = scratch.at(copy.scratch);
            break;
        }
    }
    assert(initial == expected);
}

void test_swap()
{
    const lowir::TempId a = 1;
    const lowir::TempId b = 2;
    const std::vector<PhiCopyDependency> dependencies{{a, b}, {b, a}};
    const auto plan = order_phi_copies(dependencies);
    assert(plan);
    assert(plan.scratch_count == 1);
    assert(plan.copies.size() == 3);
    assert(plan.copies[0].kind == PhiCopyKind::SaveTemporary);
    assert(plan.copies[0].source_temporary == a);
    assert(plan.copies[0].scratch == 0);
    assert(plan.copies[1].kind == PhiCopyKind::Transfer);
    assert(plan.copies[1].transfer_index == 0);
    assert(plan.copies[2].kind == PhiCopyKind::FromScratch);
    assert(plan.copies[2].destination == b);
    check_temporary_assignments(dependencies, {{a, 11}, {b, 22}});
}

void test_chain()
{
    const lowir::TempId a = 1;
    const lowir::TempId b = 2;
    const lowir::TempId c = 3;
    const lowir::TempId d = 4;
    const std::vector<PhiCopyDependency> dependencies{{a, b}, {b, c}, {c, d}};
    const auto plan = order_phi_copies(dependencies);
    assert(plan);
    assert(plan.scratch_count == 0);
    assert(plan.copies.size() == 3);
    for (std::size_t i = 0; i < plan.copies.size(); ++i) {
        assert(plan.copies[i].kind == PhiCopyKind::Transfer);
        assert(plan.copies[i].transfer_index == i);
    }
    check_temporary_assignments(dependencies, {{a, 11}, {b, 22}, {c, 33}, {d, 44}});
}

void test_literal_dependency()
{
    const lowir::TempId a = 1;
    const lowir::TempId b = 2;
    // The second transfer has a non-temporary source. Its original value
    // remains in the transfer list and is referenced by index.
    const auto plan = order_phi_copies({{b, std::nullopt}, {a, b}});
    assert(plan);
    assert(plan.scratch_count == 0);
    assert(plan.copies.size() == 2);
    assert(plan.copies[0].transfer_index == 1);
    assert(plan.copies[1].transfer_index == 0);
}

void test_self_copy_and_duplicate()
{
    const lowir::TempId a = 1;
    const auto self = order_phi_copies({{a, a}});
    assert(self);
    assert(self.copies.empty());
    const auto duplicate = order_phi_copies({{a, a}, {a, std::nullopt}});
    assert(!duplicate);
    assert(duplicate.error == PhiCopyError::DuplicateDestination);
    assert(duplicate.copies.empty());
}

} // namespace

int main()
{
    test_swap();
    test_chain();
    test_literal_dependency();
    test_self_copy_and_duplicate();
    return 0;
}
