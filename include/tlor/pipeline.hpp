/**
 * @file pipeline.hpp
 * @brief Rolling-horizon and periodic drivers chaining the steps over a period.
 */
#pragma once

#include <tlor/check.hpp>
#include <tlor/evaluate.hpp>
#include <tlor/registry.hpp>

#include <optional>
#include <string>
#include <vector>

namespace tlor {

/** @brief A method name and its parameters. */
struct MethodChoice {
    /** @brief Method name in the registry. */
    std::string name;
    /** @brief Its parameters. */
    Params params;
};

/** @brief Settings of a rolling-horizon run. */
struct RollingOptions {
    /** @brief First planned day. */
    Day first_day = 0;
    /** @brief Last planned day, included. */
    Day last_day = 0;
    /** @brief Days planned at each step. */
    std::int32_t horizon = 7;
    /** @brief Days kept from each plan before planning again. */
    std::int32_t step = 1;
    /** @brief Schedule method. */
    MethodChoice schedule;
    /** @brief Route method. */
    MethodChoice route;
    /** @brief Improve method, if any. */
    std::optional<MethodChoice> improve;
    /** @brief Objective weights given to the methods. */
    Params weights;
    /** @brief Evaluation parameters of the final evaluation. */
    Params evaluation;
    /** @brief Bounds on the waste left after last_day, as FinalFill reads them; empty means its defaults. */
    Params final_fill;
    /** @brief Whether to check the kept days after each step and count violations in the report. */
    bool check_each_step = false;
};

/** @brief Outcome of a rolling-horizon run. */
struct RollingResult {
    /** @brief Plan and routes from first_day to last_day. */
    Solution solution;
    /** @brief Evaluation with the realized demand. */
    Evaluation evaluation;
    /** @brief Violations with the realized demand. */
    std::vector<Violation> violations;
    /** @brief State after last_day. */
    State end_state;
};

/**
 * @brief Every step days: plans horizon days, routes them, improves them if asked, keeps the first step days and
 * advances the state with the realized demand (the predicted one when realized is null).
 *
 * Each plan reaching last_day is closed first: collections are added on its last working days, while the predicted
 * loads fit the available trucks, until the points meet options.final_fill after last_day, the total being compared
 * with the initial state. The final check reports what the realized demand still leaves above the bounds.
 */
RollingResult run_rolling(const Instance& instance, const Fleet& fleet, const State& initial,
                          const RollingOptions& options, const Demand* realized, Report* report);

/** @brief Settings of a periodic run. */
struct PeriodicOptions {
    /** @brief First planned day, also the first day of the pattern. */
    Day first_day = 0;
    /** @brief Last planned day, included. */
    Day last_day = 0;
    /** @brief Days of the pattern, repeated from first_day. */
    std::int32_t period = 7;
    /** @brief Schedule method that builds the pattern. */
    MethodChoice schedule;
    /** @brief Route method of each pattern day. */
    MethodChoice route;
    /** @brief Objective weights given to the methods. */
    Params weights;
    /** @brief Evaluation parameters of the final evaluation. */
    Params evaluation;
    /** @brief Bounds on the waste left after last_day, as FinalFill reads them; empty means its defaults. */
    Params final_fill;
};

/** @brief Outcome of a periodic run. */
struct PeriodicResult {
    /** @brief The pattern: period days from first_day, routed with the largest load of any repetition. */
    Solution pattern;
    /** @brief The pattern repeated from first_day to last_day, plan and routes, closed to meet the final fill. */
    Solution solution;
    /** @brief Evaluation of the repeated solution with the realized demand. */
    Evaluation evaluation;
    /** @brief Violations of the repeated solution with the realized demand. */
    std::vector<Violation> violations;
    /** @brief State after last_day with the realized demand. */
    State end_state;
};

/**
 * @brief Plans a pattern of period days from first_day, routes each pattern day with the largest load it collects
 * in any repetition under the predicted demand, repeats plan and routes up to last_day, then checks and evaluates
 * the result with the realized demand (the predicted one when realized is null). The repeated plan is closed as in
 * run_rolling, and the days that gain collections are routed on their own.
 *
 * Throws Status::invalid_argument when period is not in [1, last_day - first_day + 1] or when the fleet's
 * availability does not repeat with the period, truck by truck.
 */
PeriodicResult run_periodic(const Instance& instance, const Fleet& fleet, const State& initial,
                            const PeriodicOptions& options, const Demand* realized, Report* report);

}
