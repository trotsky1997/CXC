#include "resident_dependency_graph.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
using Graph = ResidentDependencyGraph;
using Id = Graph::MaterialId;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "resident dependency graph unit failure: " << message << '\n';
        std::exit(1);
    }
}

void expect_dirty(const Graph& graph, const std::vector<Id>& expected) {
    check(graph.dirty_list() == expected, "dirty list");
}

void exercise_graph() {
    Graph graph(8, Device::cpu);
    std::string error;
    const char bytes[] = {'a', 'b'};
    check(graph.put(Id{1}, 1, bytes, 2, {}, error), "insert root");
    check(graph.put(Id{2}, 1, bytes, 1, {Id{1}}, error), "insert branch");
    check(graph.put(Id{3}, 1, bytes, 1, {Id{1}}, error), "insert branch");
    check(graph.put(Id{4}, 1, bytes, 1, {Id{3}, Id{2}, Id{2}}, error), "insert join");
    check(graph.put(Id{9}, 1, bytes, 1, {}, error), "insert independent node");
    check(graph.resident_bytes() == 6 && graph.node_count() == 5, "accounting");
    expect_dirty(graph, {Id{1}, Id{2}, Id{3}, Id{4}, Id{9}});
    Graph::NodeInfo info;
    check(graph.info(Id{4}, info, error), "node info");
    check(info.dependencies == std::vector<Id>({Id{2}, Id{3}}), "normalized dependencies");
    check(!graph.mark_clean(Id{4}, 1, error), "dirty dependency rejected");
    for (std::uint64_t id : {1, 2, 3, 4, 9})
        check(graph.mark_clean(Id{id}, 1, error), "mark clean");
    expect_dirty(graph, {});

    check(!graph.put(Id{1}, 2, bytes, 2, {Id{4}}, error), "cycle rejected");
    check(!error.empty(), "cycle error");
    check(!graph.put(Id{1}, 1, bytes, 2, {}, error), "old generation rejected");
    check(!graph.put(Id{1}, 2, bytes, 5, {}, error), "budget rejected");
    check(!graph.put(Id{8}, 1, nullptr, 1, {}, error), "null bytes rejected");
    check(!graph.put(Id{8}, 1, bytes, 1, {Id{7}}, error), "missing dependency rejected");
    expect_dirty(graph, {});
    char output[2] = {};
    check(graph.read(Id{1}, 1, 0, output, 2, error), "read original");
    check(output[0] == 'a' && output[1] == 'b', "original bytes preserved");

    check(graph.put(Id{1}, 2, "cd", 2, {}, error), "update root");
    expect_dirty(graph, {Id{1}, Id{2}, Id{3}, Id{4}});
    check(!graph.mark_clean(Id{1}, 1, error), "stale generation rejected");
    check(graph.mark_clean(Id{1}, 2, error), "clean updated root");
    check(graph.mark_clean(Id{2}, 1, error), "clean branch");
    check(graph.mark_clean(Id{3}, 1, error), "clean branch");
    check(graph.mark_clean(Id{4}, 1, error), "clean join");
    check(graph.drop(Id{2}, error), "drop branch");
    expect_dirty(graph, {Id{4}});
    check(!graph.mark_clean(Id{4}, 1, error), "missing dependency prevents clean");
    check(!graph.drop(Id{2}, error), "missing drop rejected");
    check(!graph.put(Id{2}, 2, bytes, 1, {Id{4}}, error), "cycle through restored ID rejected");
    check(graph.put(Id{2}, 2, bytes, 1, {Id{1}}, error), "restore branch");
    expect_dirty(graph, {Id{2}, Id{4}});
    check(graph.mark_clean(Id{2}, 2, error), "clean restored branch");
    check(graph.mark_clean(Id{4}, 1, error), "clean restored join");
    check(graph.drop(Id{1}, error), "drop root");
    expect_dirty(graph, {Id{2}, Id{3}, Id{4}});
    check(graph.resident_bytes() == 4, "drop releases budget");
    check(graph.close(error), "close graph");
    check(graph.closed() && graph.node_count() == 0, "closed state");
    expect_dirty(graph, {});
    check(!graph.put(Id{1}, 3, bytes, 1, {}, error), "closed put rejected");
}

void exercise_budget_and_edges() {
    Graph graph(2, Device::cpu);
    std::string error;
    check(graph.put(Id{0}, 0, "ab", 2, {}, error), "fill budget");
    check(!graph.put(Id{1}, 1, "x", 1, {}, error), "overflow rejected");
    check(graph.put(Id{0}, 1, "a", 1, {}, error), "shrink material");
    check(graph.put(Id{1}, 1, "b", 1, {Id{0}}, error), "reuse budget");
    check(!graph.put(Id{0}, 2, "a", 1, {Id{0}}, error), "self cycle rejected");
    check(graph.put(Id{2}, 1, nullptr, 0, {Id{1}}, error), "empty material");
    check(graph.mark_clean(Id{0}, 1, error), "clean zero ID");
    check(graph.mark_clean(Id{1}, 1, error), "clean dependent");
    check(graph.mark_clean(Id{2}, 1, error), "clean transitive dependent");
    check(graph.drop(Id{0}, error), "drop zero ID");
    expect_dirty(graph, {Id{1}, Id{2}});
    check(graph.put(Id{0}, 2, "a", 1, {}, error), "restore zero ID");
    expect_dirty(graph, {Id{0}, Id{1}, Id{2}});
}
}

int main() {
    exercise_graph();
    exercise_budget_and_edges();
    return 0;
}
