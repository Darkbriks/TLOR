#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "ortools/sat/cp_model.h"
#include "ortools/sat/cp_model_solver.h"
#include "ortools/sat/sat_parameters.pb.h"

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

public:
    weekPolicy(Matrix D, Vector_int dur_max)
        : D(D),
          P(7, std::vector<bool>(D.size(), false)),
          dur_max(dur_max) {}

    bool computePolicy() {
        CpModelBuilder model;

        const int nb_jours = 7;
        const int nb_jours_ouvres = 5;  // lundi..vendredi
        const int nb_taches = static_cast<int>(D.size());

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
        const double ECHELLE = 1.0;  // multiplier (ex. 10 ou 100) si D a des decimales
        LinearExpr cout_distance;
        int64_t cout_distance_max = 0;
        for (int jour = 0; jour < nb_jours_ouvres; ++jour) {
            for (int a = 0; a < nb_taches; ++a) {
                for (int b = a + 1; b < nb_taches; ++b) {
                    const int64_t poids = static_cast<int64_t>(std::llround(D[a][b] * ECHELLE));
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

        SatParameters params;
        params.set_max_time_in_seconds(30.0);
        const CpSolverResponse response = SolveWithParameters(model.Build(), params);

        if (response.status() != CpSolverStatus::FEASIBLE &&
            response.status() != CpSolverStatus::OPTIMAL) {
            std::cerr << "Aucune solution faisable trouvee. Statut du solveur : "
                      << static_cast<int>(response.status()) << '\n';
            return false;
        }

        for (int jour = 0; jour < nb_jours; ++jour) {
            for (int tache = 0; tache < nb_taches; ++tache) {
                P[jour][tache] = SolutionBooleanValue(response, x[jour][tache]);
            }
        }
        return true;
    }

    Policy getPolicy() { return P; }
};

int main() {
    Matrix D{
        {0, 4, 8, 7, 3, 6},
        {4, 0, 5, 6, 7, 4},
        {8, 5, 0, 3, 6, 9},
        {7, 6, 3, 0, 5, 2},
        {3, 7, 6, 5, 0, 4},
        {6, 4, 9, 2, 4, 0},
    };
    Vector_int dur_max{3, 2, 4, 3, 2, 4};

    weekPolicy policy(D, dur_max);
    if (!policy.computePolicy()) {
        return 1;
    }

    const Policy P = policy.getPolicy();
    const char* jours[] = {"Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi", "Dimanche"};

    std::cout << "Planning faisable trouve (X = visite) :\n";
    for (std::size_t tache = 0; tache < D.size(); ++tache) {
        std::cout << "Tache " << tache + 1 << " : ";
        for (std::size_t jour = 0; jour < P.size(); ++jour) {
            if (P[jour][tache]) {
                std::cout << jours[jour] << ' ';
            }
        }
        std::cout << '\n';
    }
    return 0;
}