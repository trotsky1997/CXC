#include "../src/gpu_compile/resident_artifact_leases.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
using Store = ResidentArtifactStore;
using Id = Store::ArtifactId;

void test_dependencies_and_leases() {
    Store store(64, Device::cpu);
    std::string error;
    const unsigned char a[] = {1, 2, 3, 4};
    const unsigned char b[] = {5, 6};
    const Id root{1}, middle{2}, leaf{3};
    assert(store.publish(root, 1, a, sizeof(a), {}, error));
    assert(store.publish(middle, 2, b, sizeof(b), {root, root}, error));
    assert(store.publish(leaf, 3, b, sizeof(b), {middle}, error));
    assert(store.resident_bytes() == 8);
    Store::ArtifactInfo info;
    assert(store.info(middle, info, error));
    assert(!info.dirty && info.dependencies.size() == 1);
    assert(info.dependencies[0] == root && info.allocation == Device::cpu);
    Store::Lease old;
    assert(store.acquire(root, 1, old, error));
    assert(!store.acquire(root, 99, old, error));
    assert(old);
    assert(store.publish(root, 4, b, sizeof(b), {}, error));
    assert(store.resident_bytes() == 10);
    const auto dirty = store.dirty_list();
    assert(dirty.size() == 2 && dirty[0] == middle && dirty[1] == leaf);
    Store::Lease current;
    assert(!store.acquire(middle, 2, current, error));
    assert(!store.publish(leaf, 5, b, sizeof(b), {middle}, error));
    unsigned char output[4] = {};
    assert(old.read(0, output, sizeof(output), error));
    assert(output[0] == 1 && output[3] == 4);
    assert(!old.read(3, output, 2, error));
    assert(!old.read(std::numeric_limits<std::size_t>::max(), output, 1, error));
    assert(!old.read(0, nullptr, 1, error));
    assert(old.read(4, nullptr, 0, error));
    old.release();
    old.release();
    assert(store.resident_bytes() == 6);
    assert(store.publish(middle, 5, b, sizeof(b), {root}, error));
    assert(store.publish(leaf, 6, b, sizeof(b), {middle}, error));
    assert(store.dirty_list().empty());
    assert(!store.publish(root, 7, a, sizeof(a), {leaf}, error));
    assert(store.dirty_list().empty());
    assert(store.acquire(root, 4, current, error));
    assert(current.read(0, output, 2, error));
    assert(output[0] == 5 && output[1] == 6);
    assert(store.invalidate(root, error));
    assert(store.dirty_list().size() == 3);
    assert(current.read(0, output, 2, error));
    assert(store.drop(root, error));
    assert(store.artifact_count() == 2);
    assert(!store.publish(middle, 7, b, sizeof(b), {root}, error));
    assert(store.publish(root, 7, a, sizeof(a), {}, error));
    assert(store.publish(middle, 8, b, sizeof(b), {root}, error));
    assert(store.publish(leaf, 9, b, sizeof(b), {middle}, error));
    assert(store.dirty_list().empty());
    store.close();
    store.close();
    assert(store.closed() && store.artifact_count() == 0);
    assert(store.resident_bytes() == 2);
    assert(current.read(0, output, 2, error));
    assert(!store.acquire(root, 7, old, error));
    assert(!store.publish(root, 10, a, sizeof(a), {}, error));
    current.release();
    assert(store.resident_bytes() == 0);
}

void test_capacity_and_failures() {
    Store store(4, Device::cpu);
    std::string error;
    const Id id{0}, other{1};
    const unsigned char bytes[] = {9, 8, 7, 6};
    assert(store.publish(id, 0, bytes, sizeof(bytes), {}, error));
    assert(!store.publish(id, 0, bytes, 1, {}, error));
    assert(!store.publish(other, 1, nullptr, 1, {}, error));
    assert(!store.publish(id, 1, bytes, 1, {}, error));
    assert(store.resident_bytes() == 4 && store.artifact_count() == 1);
    Store::Lease lease;
    assert(store.acquire(id, 0, lease, error));
    assert(store.drop(id, error));
    assert(store.resident_bytes() == 4);
    assert(!store.publish(other, 1, bytes, 1, {}, error));
    lease.release();
    assert(store.resident_bytes() == 0);
    assert(store.publish(other, 1, bytes, 1, {}, error));
    assert(!store.publish(id, 2, bytes, 1, {id}, error));
    assert(!store.publish(id, 2, bytes, 1, {Id{99}}, error));
    assert(store.publish(id, 2, nullptr, 0, {}, error));
    assert(store.acquire(id, 2, lease, error));
    assert(lease.read(0, nullptr, 0, error));
    assert(!lease.read(1, nullptr, 0, error));
    Store::Lease moved(std::move(lease));
    assert(!lease && moved);
    lease = std::move(moved);
    assert(lease && !moved);
}

void test_lease_outlives_store() {
    Store::Lease lease;
    std::string error;
    {
        Store store(3, Device::cpu);
        const unsigned char bytes[] = {42, 17, 3};
        assert(store.publish(Id{7}, 100, bytes, sizeof(bytes), {}, error));
        assert(store.acquire(Id{7}, 100, lease, error));
    }
    unsigned char output[3] = {};
    assert(lease.read(0, output, 3, error));
    assert(output[0] == 42 && output[1] == 17 && output[2] == 3);
    lease.release();
    assert(!lease.read(0, output, 1, error));
    Store::ArtifactInfo info;
    assert(!lease.info(info, error));
}

void test_automatic_storage() {
    Store store(16, Device::automatic);
    std::string error;
    const unsigned char bytes[] = {11, 22, 33};
    assert(store.publish(Id{1}, 1, bytes, sizeof(bytes), {}, error));
    Store::Lease lease;
    assert(store.acquire(Id{1}, 1, lease, error));
    Store::ArtifactInfo info;
    assert(lease.info(info, error));
    assert(info.allocation == Device::cpu || info.allocation == Device::gpu);
    unsigned char output[3] = {};
    assert(lease.read(0, output, 3, error));
    assert(output[0] == 11 && output[1] == 22 && output[2] == 33);
}
}

int main() {
    test_dependencies_and_leases();
    test_capacity_and_failures();
    test_lease_outlives_store();
    test_automatic_storage();
    return 0;
}
