#include "methods/methods.hpp"

#include <tlor/error.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "ortools/sat/cp_model.h"
#include "ortools/sat/cp_model_solver.h"
#include "ortools/sat/sat_parameters.pb.h"

namespace {

using namespace operations_research;
using namespace operations_research::sat;
using Policy = std::vector<std::vector<bool>>;
using Vector_int = std::vector<int>;

class weekPolicy2 {
private:
    Policy P;          // P[jour][tache] = true si la tache est visitee ce jour-la.
    Vector_int dur_max;  // Nombre de jours max tolérés sans visite pour chaque tache.
    int nb_jours_ouvres;
    tlor::Params params;

public:
    weekPolicy2(tlor::Params params, Vector_int dur_max, const int nb_jours_ouvres = 5)
        : P(7),
          dur_max(std::move(dur_max)),
          nb_jours_ouvres(nb_jours_ouvres),
          params(std::move(params)) {}

    bool computePolicy() {
        CpModelBuilder model;

        constexpr int nb_jours = 7;
        const auto nb_taches = static_cast<int>(dur_max.size());
        P.assign(nb_jours, std::vector<bool>(dur_max.size(), false));

        // x[jour][tache] = 1 si on visite la tache ce jour-la
        std::vector<std::vector<BoolVar>> x(nb_jours);
        for (int jour = 0; jour < nb_jours; ++jour) {
            x[jour].reserve(nb_taches);
            for (int tache = 0; tache < nb_taches; ++tache) {
                x[jour].push_back(model.NewBoolVar());
                if (jour >= nb_jours_ouvres) {
                    model.AddEquality(x[jour][tache], 0);  // pas de visite le week-end
                }
            }
        }

        // Contrainte de service : dans toute fenetre de (dur_max + 1) jours
        // consecutifs (cyclique sur la semaine), au moins une visite.
        for (int tache = 0; tache < nb_taches; ++tache) {
            const int taille_fenetre = dur_max[tache] + 1;
            for (int debut = 0; debut < nb_jours; ++debut) {
                LinearExpr visites_fenetre;
                for (int decalage = 0; decalage < taille_fenetre; ++decalage) {
                    visites_fenetre += x[(debut + decalage) % nb_jours][tache];
                }
                model.AddGreaterOrEqual(visites_fenetre, 1);
            }
        }

        // charge_max >= nombre de taches de chaque jour (minimax)
        IntVar charge_max = model.NewIntVar(Domain(0, nb_taches));
        for (int jour = 0; jour < nb_jours_ouvres; ++jour) {
            LinearExpr charge;
            for (int tache = 0; tache < nb_taches; ++tache) {
                charge += x[jour][tache];
            }
            model.AddLessOrEqual(charge, charge_max);
        }

        model.Minimize(charge_max);

        SatParameters sat_parameters;
        if (params.get_bool("reproducibility")) {
            sat_parameters.set_max_deterministic_time(params.get_double("time_limit_s"));
            sat_parameters.set_random_seed(static_cast<int>(params.get_int("seed")));
            sat_parameters.set_interleave_search(true);
        } else {
            sat_parameters.set_max_time_in_seconds(params.get_double("time_limit_s"));
            sat_parameters.set_random_seed(static_cast<int>(params.get_int("seed")));
        }
        const CpSolverResponse response = SolveWithParameters(model.Build(), sat_parameters);

        if (response.status() != CpSolverStatus::FEASIBLE &&
            response.status() != CpSolverStatus::OPTIMAL) {
            std::cerr << "No feasible solution found. Solver status: " << response.status() << '\n';
            return false;
        }

        for (int jour = 0; jour < nb_jours; ++jour) {
            for (int tache = 0; tache < nb_taches; ++tache) {
                P[jour][tache] = SolutionBooleanValue(response, x[jour][tache]);
            }
        }
        return true;
    }

    [[nodiscard]] Policy getPolicy() const { return P; }
};

}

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

Week week_of(const ScheduleRequest& r) {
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
        std::format("week_policy2 needs trucks every day, or on 5 days in a row then none on the next 2 "
                    "of each week, and the fleet does neither from day {} to {}",
                    r.start_day, end - 1));
}

}

Plan schedule_week_policy2(const ScheduleRequest& request) {
    const Instance& instance = request.instance;
    if (request.repeat_until >= request.start_day + request.horizon && request.horizon % week != 0) {
        throw Error(Status::invalid_argument,
            std::format("week_policy2 plans whole weeks: a repeated plan needs a horizon that is a multiple of 7, not {}",
                std::to_string(request.horizon)));
    }
    const auto [working_days, offset] = week_of(request);
    const std::int32_t min_dur_max = week - working_days;
    const std::vector<Node> points = instance.active_points();
    Vector_int dur_max;
    {
        Phase phase(request.report, "dur_max");
        const double default_threshold = request.params.get_double("threshold");
        const std::vector<double>* thresholds = request.params.get_bool("use_point_threshold") ? instance.attribute("threshold") : nullptr;
        const std::vector<double>* max_days = instance.attribute("max_days");
        std::int64_t unservable = 0;
        for (Node point : points) {
            const double limit = finite_or(thresholds, point, default_threshold) * instance.capacity(point);
            std::int32_t gap = longest_gap(request, point, limit);
            if (const double cap = finite_or(max_days, point, 0.0); cap > 0) {
                gap = std::min(gap, static_cast<std::int32_t>(std::floor(cap)));
            }
            if (gap - 1 < min_dur_max) {
                ++unservable;
            }
            dur_max.push_back(std::clamp(gap - 1, min_dur_max, week - 1));
        }
        count(request.report, "unservable_points", unservable);
    }
    Phase phase(request.report, "solve");
    weekPolicy2 policy(request.params, std::move(dur_max), working_days);
    if (!policy.computePolicy()) {
        throw Error(Status::infeasible, "week_policy2: CP-SAT found no week within time_limit_s");
    }
    const Policy P = policy.getPolicy();
    Plan plan(request.start_day, request.horizon);
    std::int64_t collections = 0;
    for (Day day = request.start_day; day < plan.end(); ++day) {
        const auto jour = static_cast<std::size_t>((day - request.start_day + offset) % week);
        for (std::size_t tache = 0; tache < points.size(); ++tache) {
            if (P[jour][tache]) {
                plan.add(day, points[tache]);
                ++collections;
            }
        }
    }
    count(request.report, "collections", collections);
    return plan;
}

MethodInfo week_policy2_info() {
    using enum tlor::ParamType;
    return MethodInfo{
        .name = "week_policy2",
        .description = "Weekly pattern from CP-SAT: minimize the maximum number of tasks per day",
        .params = {
            {.name = "threshold", .type = real, .default_value = 0.85, .min = 1e-9, .max = 1.0, .description = "Fill rate a point must not exceed, from 0 to 1"},
            {.name = "use_point_threshold", .type = boolean, .default_value = true, .min = std::nullopt, .max = std::nullopt, .description = "Use the per-point 'threshold' attribute when it is set"},
            {.name = "reproducibility", .type = boolean, .default_value = true, .min = std::nullopt, .max = std::nullopt, .description = "Set the solver to be reproducible"},
            {.name = "time_limit_s", .type = real, .default_value = 30.0, .min = 1e-9, .max = std::nullopt, .description = "Time CP-SAT may search, in seconds of deterministic time when 'reproducibility' is true, or of wall-clock time when false"},
            {.name = "seed", .type = integer, .default_value = std::int64_t{0}, .min = 0.0, .max = 2147483647.0, .description = "Seed of CP-SAT's random choices"},
        },
        .builtin = true,
    };
}

}
