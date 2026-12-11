#pragma once

#include <tlor/demand.hpp>
#include <tlor/error.hpp>
#include <tlor/final_fill.hpp>
#include <tlor/fleet.hpp>
#include <tlor/instance.hpp>
#include <tlor/params.hpp>
#include <tlor/plan.hpp>
#include <tlor/report.hpp>
#include <tlor/state.hpp>

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tlor::detail {

void validate_run(const Instance& instance, const Fleet& fleet, const State& initial, Day first_day, Day last_day,
                  const Demand* realized, const Params& weights);

void prefixed(Params& into, const std::string& prefix, const Params& from);

void record_shared(Params& into, const Params& weights, const Params& evaluation, const FinalFill& final_fill,
                   const Fleet& fleet, Day first_day, Day last_day);

std::vector<Day> meet_final_fill(const Instance& instance, const Fleet& fleet, const State& start, Plan& plan,
                                 const FinalFill& final_fill, double total_limit_kg, Report* report);

template <class Run>
auto driver_call(Report* report, CallInfo info, Run run) {
    if (report != nullptr) {
        report->begin_call(std::move(info));
    }
    try {
        auto result = run();
        if (report != nullptr) {
            report->end_call(Status::ok, result.evaluation.total);
        }
        return result;
    } catch (const Error& e) {
        if (report != nullptr && report->in_call()) {
            report->end_call(e.status(), std::nullopt);
        }
        throw;
    } catch (...) {
        if (report != nullptr && report->in_call()) {
            report->end_call(Status::internal_error, std::nullopt);
        }
        throw;
    }
}

}
