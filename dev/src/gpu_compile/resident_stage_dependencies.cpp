#include "resident_stage_dependencies.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace cxc { namespace gpu_compile {

ResidentStageDependencies::ResidentStageDependencies(ResidentDependencyGraph& graph,
                                                     MaterialId result_id,
                                                     std::uint64_t result_generation,
                                                     std::vector<Input> inputs)
    : graph_(graph), result_id_(result_id), result_generation_(result_generation),
      inputs_(std::move(inputs)) {}

bool ResidentStageDependencies::add_stage(Stage stage, std::string& error) {
    if (completed_) {
        error = "cannot add a stage after execution";
        return false;
    }
    if (!stage) {
        error = "stage callback is empty";
        return false;
    }
    stages_.push_back(std::move(stage));
    error.clear();
    return true;
}

bool ResidentStageDependencies::execute() {
    completed_ = false;
    result_.clear();
    error_.clear();
    if (cancelled_) {
        error_ = "resident stage job cancelled";
        return false;
    }
    if (graph_.closed()) {
        error_ = "resident dependency graph is closed";
        return false;
    }
    if (stages_.empty()) {
        error_ = "resident stage job has no phases";
        return false;
    }

    std::vector<MaterialId> dependency_ids;
    dependency_ids.reserve(inputs_.size());
    for (std::size_t i = 0; i < inputs_.size(); ++i) {
        if (cancelled_) {
            error_ = "resident stage job cancelled";
            return false;
        }
        Input& input = inputs_[i];
        if (std::find(dependency_ids.begin(), dependency_ids.end(), input.id) != dependency_ids.end()) {
            error_ = "duplicate input material ID";
            return false;
        }
        ResidentDependencyGraph::NodeInfo info;
        if (!graph_.info(input.id, info, error_)) return false;
        if (info.generation != input.generation) {
            error_ = "input material generation is stale";
            return false;
        }
        if (info.dirty) {
            error_ = "input material is dirty";
            return false;
        }
        if (input.bytes.size() != info.size) {
            error_ = "input byte count does not match retained material";
            return false;
        }
        if (!input.bytes.empty() && !graph_.read(input.id, input.generation, 0,
                                                  input.bytes.data(), input.bytes.size(), error_))
            return false;
        dependency_ids.push_back(input.id);
    }

    std::vector<char> previous;
    for (const Stage& stage : stages_) {
        if (cancelled_) {
            error_ = "resident stage job cancelled";
            return false;
        }
        std::vector<char> next;
        if (!stage(inputs_, previous, next, error_)) {
            if (error_.empty()) error_ = "resident stage failed";
            return false;
        }
        if (cancelled_) {
            error_ = "resident stage job cancelled";
            return false;
        }
        if (next.size() > graph_.budget()) {
            error_ = "resident stage result exceeds graph byte budget";
            return false;
        }
        previous = std::move(next);
    }

    if (cancelled_) {
        error_ = "resident stage job cancelled";
        return false;
    }
    if (!graph_.put(result_id_, result_generation_, previous.empty() ? nullptr : previous.data(),
                    previous.size(), dependency_ids, error_)) return false;
    result_ = std::move(previous);
    completed_ = true;
    return true;
}

} } // namespace cxc::gpu_compile
