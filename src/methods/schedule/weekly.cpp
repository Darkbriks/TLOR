#include "methods/schedule/weekly.hpp"

#include <tlor/error.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace tlor {

namespace {

constexpr std::int32_t week = 7;
constexpr std::int32_t weekdays = 5;

struct Week {
    std::int32_t working_days;
    std::int32_t offset;
};

double finite_or(const std::vector<double>* values, const Node node, const double fallback) {
    if (values == nullptr) {
        return fallback;
    }
    const double v = (*values)[static_cast<std::size_t>(node)];
    return std::isfinite(v) ? v : fallback;
}

std::int32_t longest_gap(const ScheduleRequest& r, const Node point, const double limit) {
    const std::int32_t days = r.repeat_until - r.start_day + 1;
    const std::int32_t longest = std::min(days, week);
    std::vector<double> window(static_cast<std::size_t>(days), 0.0);
    std::int32_t gap = 0;
    for (std::int32_t g = 1; g <= longest; ++g) {
        double worst = 0;
        for (std::int32_t i = 0; i + g <= days; ++i) {
            double& sum = window[static_cast<std::size_t>(i)];
            sum += r.instance.demand().at(r.start_day + i + g - 1, point);
            worst = std::max(worst, sum);
        }
        if (worst > limit) {
            break;
        }
        gap = g;
    }
    return gap;
}

Week week_of(const ScheduleRequest& r, const std::string_view method) {
    const Day end = std::min(r.start_day + std::max(r.horizon, week), r.fleet.day_count());
    for (const std::int32_t working : {week, weekdays}) {
        for (std::int32_t offset = 0; offset < week; ++offset) {
            bool fits = true;
            for (Day day = r.start_day; fits && day < end; ++day) {
                fits = (day - r.start_day + offset) % week >= working || r.fleet.available_count(day) > 0;
            }
            if (fits) {
                return {.working_days = working, .offset = offset};
            }
        }
    }
    throw Error(Status::invalid_argument,
        std::format("{} needs trucks every day, or on 5 days in a row then none on the next 2 "
                    "of each week, and the fleet does neither from day {} to {}",
                    method, r.start_day, end - 1));
}

}

Plan schedule_weekly(const ScheduleRequest& request, const std::string_view method, const WeeklySolver& solve) {
    const Instance& instance = request.instance;
    if (request.repeat_until >= request.start_day + request.horizon && request.horizon % week != 0) {
        throw Error(Status::invalid_argument,
            std::format("{} plans whole weeks: a repeated plan needs a horizon that is a multiple of 7, not {}",
                method, request.horizon));
    }
    const auto [working_days, offset] = week_of(request, method);
    const std::int32_t min_dur_max = week - working_days;
    WeeklyProblem problem{.points = instance.active_points(), .dur_max = {}, .working_days = working_days};
    {
        Phase phase(request.report, "dur_max");
        const double default_threshold = request.params.get_double("threshold");
        const std::vector<double>* thresholds = request.params.get_bool("use_point_threshold") ? instance.attribute("threshold") : nullptr;
        const std::vector<double>* max_days = instance.attribute("max_days");
        std::int64_t unservable = 0;
        for (const Node point : problem.points) {
            const double limit = finite_or(thresholds, point, default_threshold) * instance.capacity(point);
            std::int32_t gap = longest_gap(request, point, limit);
            if (const double cap = finite_or(max_days, point, 0.0); cap > 0) {
                gap = std::min(gap, static_cast<std::int32_t>(std::floor(cap)));
            }
            if (gap - 1 < min_dur_max) {
                ++unservable;
            }
            problem.dur_max.push_back(std::clamp(gap - 1, min_dur_max, week - 1));
        }
        count(request.report, "unservable_points", unservable);
    }
    Phase phase(request.report, "solve");
    const std::optional<WeeklyPolicy> policy = solve(problem);
    if (!policy) {
        throw Error(Status::infeasible, std::format("{}: CP-SAT found no week within time_limit_s", method));
    }
    Plan plan(request.start_day, request.horizon);
    std::int64_t collections = 0;
    for (Day day = request.start_day; day < plan.end(); ++day) {
        const auto weekday = static_cast<std::size_t>((day - request.start_day + offset) % week);
        for (std::size_t i = 0; i < problem.points.size(); ++i) {
            if ((*policy)[weekday][i]) {
                plan.add(day, problem.points[i]);
                ++collections;
            }
        }
    }
    count(request.report, "collections", collections);
    return plan;
}

std::vector<ParamSpec> weekly_params() {
    using enum ParamType;
    return {
        {.name = "threshold", .type = real, .default_value = 0.85, .min = 1e-9, .max = 1.0, .description = "Fill rate a point must not exceed, from 0 to 1"},
        {.name = "use_point_threshold", .type = boolean, .default_value = true, .min = std::nullopt, .max = std::nullopt, .description = "Use the per-point 'threshold' attribute when it is set"},
        {.name = "reproducibility", .type = boolean, .default_value = true, .min = std::nullopt, .max = std::nullopt, .description = "Set the solver to be reproducible"},
        {.name = "time_limit_s", .type = real, .default_value = 30.0, .min = 1e-9, .max = std::nullopt, .description = "Time CP-SAT may search, in seconds of deterministic time when 'reproducibility' is true, or of wall-clock time when false"},
        {.name = "seed", .type = integer, .default_value = std::int64_t{0}, .min = 0.0, .max = 2147483647.0, .description = "Seed of CP-SAT's random choices"},
    };
}

}
