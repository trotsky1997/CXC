#include "../src/gpu_compile/resident_stage_dependencies.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

int main() {
    using Id = ResidentSession::MaterialId;
    std::string error;
    ResidentDependencyGraph graph(128);
    const char left[] = "left";
    const char right[] = "right";
    assert(graph.put(Id{1}, 1, left, sizeof(left) - 1, {}, error));
    assert(graph.put(Id{2}, 1, right, sizeof(right) - 1, {}, error));
    assert(graph.mark_clean(Id{1}, 1, error));
    assert(graph.mark_clean(Id{2}, 1, error));

    ResidentStageDependencies::Input a{Id{1}, 1, std::vector<char>(4)};
    ResidentStageDependencies::Input b{Id{2}, 1, std::vector<char>(5)};
    ResidentStageDependencies job(graph, Id{3}, 1, {a, b});
    assert(job.add_stage([](const std::vector<ResidentStageDependencies::Input>& inputs,
                            const std::vector<char>& previous, std::vector<char>& output,
                            std::string&) {
        assert(previous.empty());
        output = inputs[0].bytes;
        output.insert(output.end(), inputs[1].bytes.begin(), inputs[1].bytes.end());
        return true;
    }, error));
    assert(job.add_stage([](const std::vector<ResidentStageDependencies::Input>&,
                            const std::vector<char>& previous, std::vector<char>& output,
                            std::string&) {
        output = previous;
        output.push_back('!');
        return true;
    }, error));
    assert(job.execute());
    ResidentDependencyGraph::NodeInfo result;
    assert(graph.info(Id{3}, result, error));
    assert(result.dependencies.size() == 2);
    assert(result.size == 10);
    assert(result.dirty);
    assert(graph.dirty_list().size() == 1);
    assert(graph.mark_clean(Id{3}, 1, error));

    // Replacing either source invalidates the multi-input result transitively.
    const char changed[] = "new-left";
    assert(graph.put(Id{1}, 2, changed, sizeof(changed) - 1, {}, error));
    assert(graph.info(Id{3}, result, error));
    assert(result.dirty);

    // A job holding an old caller generation is rejected before stage execution.
    ResidentStageDependencies stale(graph, Id{4}, 1,
        {ResidentStageDependencies::Input{Id{1}, 1, std::vector<char>(8)}});
    assert(stale.add_stage([](const std::vector<ResidentStageDependencies::Input>&,
                              const std::vector<char>&, std::vector<char>& output,
                              std::string&) {
        output.assign(1, 'x');
        return true;
    }, error));
    assert(!stale.execute());
    assert(stale.error().find("stale") != std::string::npos);

    ResidentStageDependencies cancelled(graph, Id{5}, 1, {});
    assert(cancelled.add_stage([](const std::vector<ResidentStageDependencies::Input>&,
                                  const std::vector<char>&, std::vector<char>& output,
                                  std::string&) {
        output.assign(1, 'x');
        return true;
    }, error));
    cancelled.cancel();
    assert(!cancelled.execute());
    assert(cancelled.cancelled());
    assert(!graph.info(Id{5}, result, error));
    return 0;
}
