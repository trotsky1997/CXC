#pragma once

#include "resident_dependency_graph.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// A stage receives owning copies of the exact input materials named by the
// caller. It writes an owning output buffer; insertion into the graph is done
// only after every phase succeeds.
class ResidentStageDependencies final {
public:
    using MaterialId = ResidentDependencyGraph::MaterialId;

    struct Input {
        MaterialId id{};
        std::uint64_t generation = 0;
        std::vector<char> bytes;
    };

    using Stage = std::function<bool(const std::vector<Input>& inputs,
                                     const std::vector<char>& previous_phase,
                                     std::vector<char>& output,
                                     std::string& error)>;

    ResidentStageDependencies(ResidentDependencyGraph& graph, MaterialId result_id,
                              std::uint64_t result_generation,
                              std::vector<Input> inputs);
    ResidentStageDependencies(const ResidentStageDependencies&) = delete;
    ResidentStageDependencies& operator=(const ResidentStageDependencies&) = delete;

    // Stages run in order. Each stage receives all explicit inputs and the
    // previous phase's output. A final result is committed atomically as one
    // graph material with the input IDs as its dependency list.
    bool add_stage(Stage stage, std::string& error);
    bool execute();
    void cancel() noexcept { cancelled_ = true; }
    void clear_cancel() noexcept { cancelled_ = false; }

    bool completed() const noexcept { return completed_; }
    bool cancelled() const noexcept { return cancelled_; }
    const std::string& error() const noexcept { return error_; }
    const std::vector<char>& result() const noexcept { return result_; }

private:
    ResidentDependencyGraph& graph_;
    MaterialId result_id_;
    std::uint64_t result_generation_;
    std::vector<Input> inputs_;
    std::vector<Stage> stages_;
    std::vector<char> result_;
    bool cancelled_ = false;
    bool completed_ = false;
    std::string error_;
};

} } // namespace cxc::gpu_compile
