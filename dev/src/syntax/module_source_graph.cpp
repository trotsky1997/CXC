// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_source_graph.h"

#include <map>
#include <set>
#include <utility>

namespace syntax {
namespace {
constexpr size_t maximum_sources = 64;
struct SourceGraphInspection {
    const PreprocessorOptions& options;
    const std::map<std::string,std::string>& candidates;
    ModuleSourceGraph graph;
    std::map<std::string,size_t> loaded;
    std::set<std::string> visiting;
    std::string& error;

    bool load(const std::string& spelling, size_t& index) {
        if (visiting.count(spelling)) {
            error = "cyclic module source dependency: " + spelling;
            return false;
        }
        if (auto found = loaded.find(spelling); found != loaded.end()) {
            index = found->second;
            return true;
        }
        const auto candidate = candidates.find(spelling);
        if (candidate == candidates.end()) {
            error = "no explicit module source candidate: " + spelling;
            return false;
        }
        auto node = std::make_unique<ModuleSourceNode>();
        node->path = candidate->second;
        try {
            node->syntax = std::make_unique<SyntaxUnit>(options,node->path);
            if (!node->syntax->inspect_module_source(node->document)) {
                error = node->path + ": " + node->syntax->error();
                return false;
            }
        } catch (const PreprocessError& exception) {
            error = node->path + ": " + exception.what();
            return false;
        } catch (const SourceError& exception) {
            error = node->path + ": " + exception.what();
            return false;
        }
        if (node->document.introducer.kind!="module-interface") {
            error = node->path + ": source graph requires primary interface syntax";
            return false;
        }
        if (node->document.introducer.name != spelling) {
            error = node->path + ": requested module source spelling " + spelling +
                " differs from parsed spelling " + node->document.introducer.name;
            return false;
        }
        index = graph.nodes.size();
        ModuleSourceNode* current = node.get();
        graph.nodes.push_back(std::move(node));
        loaded.emplace(spelling,index);
        visiting.insert(spelling);
        for (const auto& import : current->document.imports) {
            size_t dependency;
            if (!load(import.name,dependency)) return false;
            current->source_edges.push_back(dependency);
        }
        visiting.erase(spelling);
        return true;
    }
};
}
bool inspect_module_source_graph(const PreprocessorOptions& options,
    const std::vector<ModuleSourceCandidate>& input, const std::string& root,
    ModuleSourceGraph& result, std::string& error) {
    result = {};
    error.clear();
    if (options.language != SourceLanguage::Cxx || options.cxx_edition < 20 ||
        options.hosted || !options.builtin_declarations.empty()) {
        error = "module source inspection requires non-hosted C++20+ without a builtin prelude";
        return false;
    }
    if (input.empty() || input.size() > maximum_sources) {
        error = "module source inspection candidate count outside supported bounds";
        return false;
    }
    std::map<std::string,std::string> candidates;
    for (const auto& candidate : input) {
        if (candidate.requested_spelling.empty() || candidate.path.empty() ||
            !candidates.emplace(candidate.requested_spelling,candidate.path).second) {
            error = "empty or duplicate explicit module source candidate";
            return false;
        }
    }
    SourceGraphInspection inspection{options,candidates,{}, {}, {},error};
    size_t root_index;
    if (!inspection.load(root,root_index)) return false;
    result = std::move(inspection.graph);
    return true;
}
}
