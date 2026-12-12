#include <tlor/pipeline.hpp>

#include "pipeline/common.hpp"

#include <tlor/error.hpp>
#include <tlor/simulate.hpp>
#include <tlor/steps.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace tlor {

namespace {

[[noreturn]] void invalid(const std::string& message) { throw Error(Status::invalid_argument, message); }

Day pattern_day(const PeriodicOptions& o, Day day) { return o.first_day + (day - o.first_day) % o.period; }

void validate(const Instance& instance, const Fleet& fleet, const State& initial, const PeriodicOptions& o,
              const Demand* realized) {
    detail::validate_run(instance, fleet, initial, o.first_day, o.last_day, realized, o.weights);
    const std::int32_t days = o.last_day - o.first_day + 1;
    if (o.period < 1 || o.period > days) {
        invalid("the period must be between 1 and the " + std::to_string(days) + " planned days, not " +
                std::to_string(o.period));
    }
    for (Day day = o.first_day + o.period; day <= o.last_day; ++day) {
        const Day model = pattern_day(o, day);
        for (TruckId truck = 0; truck < fleet.truck_count(); ++truck) {
            if (fleet.available(day, truck) != fleet.available(model, truck)) {
                invalid("the fleet does not repeat every " + std::to_string(o.period) + " days: truck " +
                        std::to_string(truck) + " differs between day " + std::to_string(day) + " and day " +
                        std::to_string(model));
            }
        }
    }
}

Params recorded(const PeriodicOptions& o, const Params& schedule_params, const Params& route_params,
                const FinalFill& final_fill, const Fleet& fleet) {
    Params p;
    p.set("first_day", std::int64_t{o.first_day});
    p.set("last_day", std::int64_t{o.last_day});
    p.set("period", std::int64_t{o.period});
    detail::prefixed(p, "schedule.", schedule_params);
    detail::prefixed(p, "route.", route_params);
    detail::record_shared(p, o.weights, o.evaluation, final_fill, fleet, o.first_day, o.last_day);
    return p;
}

class Periodic {
public:
    Periodic(const Instance& instance, const Fleet& fleet, const State& initial, const PeriodicOptions& options,
             const FinalFill& final_fill, const Demand& actual, Report* report)
        : instance_(instance), fleet_(fleet), initial_(initial), o_(options), final_fill_(final_fill),
          actual_(actual), report_(report), days_(options.last_day - options.first_day + 1) {}

    PeriodicResult run() {
        Solution pattern(plan_pattern());
        Plan plan = tile_plan(pattern.plan());
        route_pattern(pattern, largest_loads(plan));
        std::vector<Day> closed;
        if (final_fill_.enabled) {
            Phase phase(report_, "final_fill");
            closed = detail::meet_final_fill(instance_, fleet_, initial_, plan, final_fill_,
                                             final_fill_.total_limit_kg(instance_, initial_), report_);
        }
        Solution solution(std::move(plan));
        {
            Phase phase(report_, "tile_routes");
            for (Day day = o_.first_day; day <= o_.last_day; ++day) {
                const DayRoutes* model = pattern.routes(pattern_day(o_, day));
                DayRoutes copy(day);
                for (const Route& r : model->routes()) {
                    copy.add(r);
                }
                solution.set_routes(std::move(copy));
            }
        }
        route_closed(solution, closed);
        std::vector<Violation> violations;
        {
            Phase phase(report_, "check");
            violations = check(instance_, fleet_, initial_, solution, actual_, &final_fill_);
        }
        Evaluation evaluation;
        {
            Phase phase(report_, "evaluate");
            evaluation = evaluate(instance_, fleet_, initial_, solution, actual_, o_.evaluation);
        }
        Phase phase(report_, "simulate");
        State end = simulate(instance_, initial_, o_.first_day, days_, solution.plan(), actual_).end;
        return PeriodicResult{std::move(pattern), std::move(solution), std::move(evaluation), std::move(violations),
                              std::move(end)};
    }

private:
    Plan plan_pattern() {
        Phase phase(report_, "schedule");
        return schedule(instance_, fleet_, initial_, o_.first_day, o_.period, o_.schedule.name, o_.schedule.params,
                        o_.weights, report_, o_.last_day);
    }

    Plan tile_plan(const Plan& pattern) {
        Phase phase(report_, "tile_plan");
        Plan plan(o_.first_day, days_);
        for (Day day = o_.first_day; day <= o_.last_day; ++day) {
            for (Node point : pattern.points(pattern_day(o_, day))) {
                plan.add(day, point);
            }
        }
        return plan;
    }

    std::vector<std::vector<double>> largest_loads(const Plan& plan) {
        Phase phase(report_, "loads");
        const SimulationResult sim = simulate(instance_, initial_, o_.first_day, days_, plan, instance_.demand());
        std::vector<std::vector<double>> largest(static_cast<std::size_t>(o_.period));
        for (Day day = o_.first_day; day <= o_.last_day; ++day) {
            const std::vector<double> loads = day_loads(sim, plan, day);
            auto& most = largest[static_cast<std::size_t>(pattern_day(o_, day) - o_.first_day)];
            if (most.empty()) {
                most = loads;
                continue;
            }
            for (std::size_t i = 0; i < loads.size(); ++i) {
                most[i] = std::max(most[i], loads[i]);
            }
        }
        return largest;
    }

    void route_closed(Solution& solution, const std::vector<Day>& days) {
        if (days.empty()) {
            return;
        }
        Phase phase(report_, "route_final_fill");
        const Plan& plan = solution.plan();
        const SimulationResult sim = simulate(instance_, initial_, o_.first_day, days_, plan, instance_.demand());
        for (Day day : days) {
            solution.set_routes(route(instance_, fleet_, day, plan.points(day), day_loads(sim, plan, day),
                                      o_.route.name, o_.route.params, o_.weights, report_));
        }
    }

    void route_pattern(Solution& pattern, const std::vector<std::vector<double>>& loads) {
        Phase phase(report_, "route");
        for (std::int32_t k = 0; k < o_.period; ++k) {
            const Day day = o_.first_day + k;
            const auto points = pattern.plan().points(day);
            if (points.empty()) {
                pattern.set_routes(DayRoutes(day));
                continue;
            }
            pattern.set_routes(route(instance_, fleet_, day, points, loads[static_cast<std::size_t>(k)],
                                     o_.route.name, o_.route.params, o_.weights, report_));
        }
    }

    const Instance& instance_;
    const Fleet& fleet_;
    const State& initial_;
    const PeriodicOptions& o_;
    const FinalFill& final_fill_;
    const Demand& actual_;
    Report* report_;
    std::int32_t days_;
};

}

PeriodicResult run_periodic(const Instance& instance, const Fleet& fleet, const State& initial,
                            const PeriodicOptions& options, const Demand* realized, Report* report) {
    validate(instance, fleet, initial, options, realized);
    const Registry& registry = Registry::global();
    const Params schedule_params =
        validate_params(registry.info(Step::schedule, options.schedule.name), options.schedule.params);
    const Params route_params = validate_params(registry.info(Step::route, options.route.name), options.route.params);
    const FinalFill final_fill = FinalFill::from_params(options.final_fill);
    const Demand& actual = realized != nullptr ? *realized : instance.demand();
    return detail::driver_call(
        report,
        CallInfo{"periodic", options.schedule.name + "+" + options.route.name,
                 recorded(options, schedule_params, route_params, final_fill, fleet),
                 {instance.node_count(), instance.active_point_count(), instance.day_count(), fleet.truck_count()}},
        [&] { return Periodic(instance, fleet, initial, options, final_fill, actual, report).run(); });
}

}
