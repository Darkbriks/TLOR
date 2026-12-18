#include "methods/schedule/weekly.hpp"

#include <cstdint>
#include <iostream>
#include <optional>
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

        // Nombre total de visites sur la semaine
        LinearExpr total_visites;
        for (int jour = 0; jour < nb_jours_ouvres; ++jour) {
            for (int tache = 0; tache < nb_taches; ++tache) {
                total_visites += x[jour][tache];
            }
        }

        // Poids calcule pour que la hierarchie soit stricte :
        // equilibrage >> visites
        const int64_t W_CHARGE = int64_t{nb_jours_ouvres} * nb_taches + 1;
        model.Minimize(LinearExpr(charge_max) * W_CHARGE + total_visites);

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

Plan schedule_weekly_balanced(const ScheduleRequest& request) {
    return schedule_weekly(request, "weekly_balanced", [&](const WeeklyProblem& problem) -> std::optional<WeeklyPolicy> {
        weekPolicy2 policy(request.params, problem.dur_max, problem.working_days);
        if (!policy.computePolicy()) {
            return std::nullopt;
        }
        return policy.getPolicy();
    });
}

MethodInfo weekly_balanced_info() {
    return MethodInfo{
        .name = "weekly_balanced",
        .description = "Weekly pattern from CP-SAT: the fewest points on the busiest day, then the fewest visits",
        .params = weekly_params(),
        .builtin = true,
    };
}

}
