#include <tlor/pipeline.hpp>

#include "pipeline/common.hpp"

#include <tlor/error.hpp>
#include <tlor/evaluate.hpp>
#include <tlor/simulate.hpp>
#include <tlor/steps.hpp>

#include <algorithm>
#include <optional>

#include <string>

namespace tlor {

namespace {

[[noreturn]] void invalid(const std::string& message) { throw Error(Status::invalid_argument, message); }

void validate(const Instance& instance, const Fleet& fleet, const State& initial, const RollingOptions& o,
              const Demand* realized) {
    if (o.step < 1 || o.horizon < o.step) {
        invalid("rolling needs step >= 1 and horizon >= step");
    }
    detail::validate_run(instance, fleet, initial, o.first_day, o.last_day, realized, o.weights);
}

struct Validated {
    Params schedule;
    Params route;
    std::optional<Params> improve;
};

Validated validated_params(const RollingOptions& o) {
    const Registry& registry = Registry::global();
    Validated v{validate_params(registry.info(Step::schedule, o.schedule.name), o.schedule.params),
                validate_params(registry.info(Step::route, o.route.name), o.route.params), std::nullopt};
    if (o.improve) {
        v.improve = validate_params(registry.info(Step::improve, o.improve->name), o.improve->params);
    }
    return v;
}

std::string method_label(const RollingOptions& o) {
    std::string label = o.schedule.name + "+" + o.route.name;
    if (o.improve) {
        label += "+" + o.improve->name;
    }
    return label;
}

Params recorded(const RollingOptions& o, const Validated& v, const FinalFill& final_fill, const Fleet& fleet) {
    Params p;
    p.set("first_day", std::int64_t{o.first_day});
    p.set("last_day", std::int64_t{o.last_day});
    p.set("horizon", std::int64_t{o.horizon});
    p.set("step", std::int64_t{o.step});
    p.set("check_each_step", o.check_each_step);
    detail::prefixed(p, "schedule.", v.schedule);
    detail::prefixed(p, "route.", v.route);
    if (v.improve) {
        detail::prefixed(p, "improve.", *v.improve);
        if (const Value* seed = v.improve->find("seed")) {
            p.set("seed", *seed);
        }
    }
    detail::record_shared(p, o.weights, o.evaluation, final_fill, fleet, o.first_day, o.last_day);
    return p;
}

class Rolling {
public:
    Rolling(const Instance& instance, const Fleet& fleet, const State& initial, const RollingOptions& options,
            const FinalFill& final_fill, const Demand& actual, Report* report)
        : instance_(instance), fleet_(fleet), initial_(initial), o_(options), final_fill_(final_fill),
          total_limit_kg_(final_fill.total_limit_kg(instance, initial)), actual_(actual), report_(report),
          global_(Plan(options.first_day, options.last_day - options.first_day + 1)), state_(initial) {}

    RollingResult run() {
        for (Day d = o_.first_day; d <= o_.last_day; d += o_.step) {
            window(d);
        }
        std::vector<Violation> violations;
        {
            Phase phase(report_, "check");
            violations = check(instance_, fleet_, initial_, global_, actual_, &final_fill_);
        }
        Evaluation evaluation;
        {
            Phase phase(report_, "evaluate");
            evaluation = evaluate(instance_, fleet_, initial_, global_, actual_, o_.evaluation);
        }
        return RollingResult{std::move(global_), std::move(evaluation), std::move(violations), std::move(state_)};
    }

private:
    void window(Day d) {
        const std::int32_t horizon = std::min(o_.horizon, o_.last_day + 1 - d);
        const std::int32_t keep = std::min(o_.step, horizon);
        const bool closing = final_fill_.enabled && d + horizon - 1 == o_.last_day;
        std::optional<Solution> solution;
        {
            Phase phase(report_, "schedule");
            solution.emplace(schedule(instance_, fleet_, state_, d, horizon, o_.schedule.name, o_.schedule.params,
                                      o_.weights, report_));
        }
        if (closing) {
            (void)close(*solution);
        }
        {
            Phase phase(report_, "route");
            const std::int32_t routed = o_.improve ? horizon : keep;
            std::vector<Day> days;
            for (Day day = d; day < d + routed; ++day) {
                days.push_back(day);
            }
            route_days(*solution, d, horizon, days);
        }
        if (o_.improve) {
            {
                Phase phase(report_, "improve");
                solution.emplace(improve(instance_, fleet_, state_, *solution, o_.route.name, o_.route.params,
                                         o_.improve->name, o_.improve->params, o_.weights, report_));
            }
            if (closing) {
                const std::vector<Day> changed = close(*solution);
                Phase phase(report_, "route");
                route_days(*solution, d, horizon, changed);
            }
        }
        Solution kept(Plan(d, keep));
        for (Day day = d; day < d + keep; ++day) {
            for (Node point : solution->plan().points(day)) {
                global_.plan().add(day, point);
                kept.plan().add(day, point);
            }
            if (const DayRoutes* routes = solution->routes(day)) {
                global_.set_routes(*routes);
                kept.set_routes(*routes);
            }
        }
        if (o_.check_each_step) {
            Phase phase(report_, "check");
            for (const Violation& v : check(instance_, fleet_, state_, kept, actual_)) {
                count(report_, "violations:" + std::string(to_string(v.kind)));
            }
        }
        Phase phase(report_, "simulate");
        state_ = simulate(instance_, state_, d, keep, kept.plan(), actual_).end;
    }

    std::vector<Day> close(Solution& solution) {
        Phase phase(report_, "final_fill");
        return detail::meet_final_fill(instance_, fleet_, state_, solution.plan(), final_fill_, total_limit_kg_,
                                       report_);
    }

    void route_days(Solution& solution, Day d, std::int32_t horizon, const std::vector<Day>& days) {
        const Plan& plan = solution.plan();
        const SimulationResult sim = simulate(instance_, state_, d, horizon, plan, instance_.demand());
        for (Day day : days) {
            const auto points = plan.points(day);
            if (points.empty()) {
                solution.set_routes(DayRoutes(day));
                continue;
            }
            const std::vector<double> loads = day_loads(sim, plan, day);
            solution.set_routes(
                route(instance_, fleet_, day, points, loads, o_.route.name, o_.route.params, o_.weights, report_));
        }
    }

    const Instance& instance_;
    const Fleet& fleet_;
    const State& initial_;
    const RollingOptions& o_;
    const FinalFill& final_fill_;
    double total_limit_kg_;
    const Demand& actual_;
    Report* report_;
    Solution global_;
    State state_;
};

}

RollingResult run_rolling(const Instance& instance, const Fleet& fleet, const State& initial,
                          const RollingOptions& options, const Demand* realized, Report* report) {
    validate(instance, fleet, initial, options, realized);
    const Validated validated = validated_params(options);
    const FinalFill final_fill = FinalFill::from_params(options.final_fill);
    const Demand& actual = realized != nullptr ? *realized : instance.demand();
    return detail::driver_call(
        report,
        CallInfo{"rolling", method_label(options), recorded(options, validated, final_fill, fleet),
                 {instance.node_count(), instance.active_point_count(), instance.day_count(), fleet.truck_count()}},
        [&] { return Rolling(instance, fleet, initial, options, final_fill, actual, report).run(); });
}

}
