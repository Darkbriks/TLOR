#include "methods/schedule/weekly.hpp"

#include <tlor/error.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <iostream>
#include <limits>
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

class weekPolicy3 {
private:
    Policy P;                       // P[jour][tache] = true si la tache est visitee ce jour-la.
    Vector_int dur_max;             // Nombre de jours max tolérés sans visite pour chaque tache.
    Vector_int cluster_by_task;     // Index compact du cluster de chaque tache.
    int nb_clusters;
    int nb_jours_ouvres;
    tlor::Params params;

public:
    weekPolicy3(tlor::Params params, Vector_int dur_max, Vector_int cluster_by_task, int nb_clusters,
                const int nb_jours_ouvres = 5)
        : P(7),
          dur_max(std::move(dur_max)),
          cluster_by_task(std::move(cluster_by_task)),
          nb_clusters(nb_clusters),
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

        // cluster_utilise[jour][cluster] vaut 1 si une tache du cluster est visitee.
        std::vector<std::vector<BoolVar>> cluster_utilise(nb_jours);
        for (int jour = 0; jour < nb_jours; ++jour) {
            cluster_utilise[jour].reserve(nb_clusters);
            for (int cluster = 0; cluster < nb_clusters; ++cluster) {
                BoolVar utilise = model.NewBoolVar();
                LinearExpr taches_du_cluster;
                for (int tache = 0; tache < nb_taches; ++tache) {
                    if (cluster_by_task[tache] == cluster) {
                        model.AddLessOrEqual(x[jour][tache], utilise);
                        taches_du_cluster += x[jour][tache];
                    }
                }
                model.AddLessOrEqual(utilise, taches_du_cluster);
                cluster_utilise[jour].push_back(utilise);
            }
        }

        // charge_max >= nombre de clusters distincts utilises chaque jour (minimax)
        IntVar charge_max = model.NewIntVar(Domain(0, nb_clusters));
        for (int jour = 0; jour < nb_jours_ouvres; ++jour) {
            LinearExpr charge;
            for (int cluster = 0; cluster < nb_clusters; ++cluster) {
                charge += cluster_utilise[jour][cluster];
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
        // clusters >> visites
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

namespace {

Vector_int task_cluster_indices(const Instance& instance, const std::vector<Node>& points, int& nb_clusters) {
    const std::vector<double>* cluster_ids = instance.attribute("cluster_id");
    if (cluster_ids == nullptr) {
        throw Error(Status::invalid_argument, "weekly_clustered requires the 'cluster_id' attribute");
    }

    Vector_int ids;
    ids.reserve(points.size());
    Vector_int unique_ids;
    unique_ids.reserve(points.size());
    for (const Node point : points) {
        const double id = cluster_ids->at(static_cast<std::size_t>(point));
        if (!std::isfinite(id) || id <= 0 || std::floor(id) != id ||
            id > static_cast<double>(std::numeric_limits<int>::max())) {
            throw Error(Status::invalid_argument,
                std::format("weekly_clustered needs a positive integer cluster_id for active point {}", point));
        }
        const int cluster_id = static_cast<int>(id);
        ids.push_back(cluster_id);
        unique_ids.push_back(cluster_id);
    }
    std::ranges::sort(unique_ids);
    unique_ids.erase(std::unique(unique_ids.begin(), unique_ids.end()), unique_ids.end());
    for (int& id : ids) {
        id = static_cast<int>(std::ranges::lower_bound(unique_ids, id) - unique_ids.begin());
    }
    nb_clusters = static_cast<int>(unique_ids.size());
    return ids;
}

}

Plan schedule_weekly_clustered(const ScheduleRequest& request) {
    return schedule_weekly(request, "weekly_clustered", [&](const WeeklyProblem& problem) -> std::optional<WeeklyPolicy> {
        int nb_clusters = 0;
        Vector_int cluster_by_task = task_cluster_indices(request.instance, problem.points, nb_clusters);
        weekPolicy3 policy(request.params, problem.dur_max, std::move(cluster_by_task), nb_clusters, problem.working_days);
        if (!policy.computePolicy()) {
            return std::nullopt;
        }
        return policy.getPolicy();
    });
}

MethodInfo weekly_clustered_info() {
    return MethodInfo{
        .name = "weekly_clustered",
        .description = "Weekly pattern from CP-SAT: the fewest clusters on the busiest day, then the fewest visits",
        .params = weekly_params(),
        .builtin = true,
    };
}

}
