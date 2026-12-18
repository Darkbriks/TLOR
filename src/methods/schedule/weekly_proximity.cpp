#include "methods/schedule/weekly.hpp"

#include <cmath>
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
using Matrix = std::vector<std::vector<double>>;
using Policy = std::vector<std::vector<bool>>;
using Vector_int = std::vector<int>;

class weekPolicy {
private:
    Matrix D;          // Distance matrix between tasks, excluding the depot.
    Policy P;          // P[jour][tache] = true si la tache est visitee ce jour-la.
    Vector_int dur_max;  // Nombre de jours max tolérés sans visite pour chaque tache.
    int nb_jours_ouvres;
    tlor::Params params;

public:
    weekPolicy(tlor::Params params, const Matrix& D, Vector_int dur_max, const int nb_jours_ouvres = 5)
        : D(D),
          P(7, std::vector<bool>(D.size(), false)),
          dur_max(std::move(dur_max)),
          nb_jours_ouvres(nb_jours_ouvres),
          params(std::move(params)) {}

    bool computePolicy() {
        CpModelBuilder model;

        constexpr int nb_jours = 7;
        const auto nb_taches = static_cast<int>(D.size());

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

        // Nombre total de visites sur la semaine
        LinearExpr total_visites;
        for (int jour = 0; jour < nb_jours_ouvres; ++jour) {
            for (int tache = 0; tache < nb_taches; ++tache) {
                total_visites += x[jour][tache];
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

        // Proximite : somme des distances entre paires de taches du meme jour.
        // y = 1 si a et b sont visitees le meme jour (y est force a 1 par la
        // clause, et laisse a 0 par la minimisation sinon).
        LinearExpr cout_distance;
        int64_t cout_distance_max = 0;
        for (int jour = 0; jour < nb_jours_ouvres; ++jour) {
            for (int a = 0; a < nb_taches; ++a) {
                for (int b = a + 1; b < nb_taches; ++b) {
                    constexpr double ECHELLE = 1.0; // multiplier (ex. 10 ou 100) si D a des decimales
                    const int64_t poids = std::llround(D[a][b] * ECHELLE);
                    BoolVar y = model.NewBoolVar();
                    model.AddBoolOr({x[jour][a].Not(), x[jour][b].Not(), y});
                    cout_distance += y * poids;
                    cout_distance_max += poids;
                }
            }
        }

        // Poids calcules pour que la hierarchie soit stricte :
        // visites >> equilibrage >> distance
        const int64_t W_CHARGE = cout_distance_max + 1;
        const int64_t W_VISITES = W_CHARGE * (nb_taches + 1);

        LinearExpr objectif;
        objectif += total_visites * W_VISITES;
        objectif += LinearExpr(charge_max) * W_CHARGE;
        objectif += cout_distance;
        model.Minimize(objectif);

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

Plan schedule_weekly_proximity(const ScheduleRequest& request) {
    return schedule_weekly(request, "weekly_proximity", [&](const WeeklyProblem& problem) -> std::optional<WeeklyPolicy> {
        const std::vector<Node>& points = problem.points;
        Matrix D(points.size(), std::vector<double>(points.size(), 0.0));
        for (std::size_t a = 0; a < points.size(); ++a) {
            for (std::size_t b = 0; b < points.size(); ++b) {
                D[a][b] = (request.instance.distance(points[a], points[b]) + request.instance.distance(points[b], points[a])) / 2;
            }
        }
        weekPolicy policy(request.params, D, problem.dur_max, problem.working_days);
        if (!policy.computePolicy()) {
            return std::nullopt;
        }
        return policy.getPolicy();
    });
}

MethodInfo weekly_proximity_info() {
    return MethodInfo{
        .name = "weekly_proximity",
        .description = "Weekly pattern from CP-SAT: fewest visits, then the lightest busiest day, then points close together on the same day",
        .params = weekly_params(),
        .builtin = true,
    };
}

}
