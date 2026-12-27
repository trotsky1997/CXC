// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <string_view>
namespace cxc::formal {
// Shared bounded observation vocabulary, never an admission decision.
enum class Status { observed,refused,not_applicable };
enum class State { observed,refused,not_run,pending };
inline constexpr std::string_view name(Status s) {
    switch(s) {
    case Status::observed:return "observed";
    case Status::refused:return "refused";
    case Status::not_applicable:return "not-applicable";
    }
    return "refused";
}
inline constexpr std::string_view name(State s) {
    switch(s) {
    case State::observed:return "observed";
    case State::refused:return "refused";
    case State::not_run:return "not-run";
    case State::pending:return "pending";
    }
    return "refused";
}
struct Obligation {
    std::string_view id;
    State state=State::not_run;
    std::string reason;
};
} // namespace cxc::formal
