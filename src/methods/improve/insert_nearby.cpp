#include "methods/methods.hpp"

#include <tlor/simulate.hpp>
#include <tlor/steps.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <vector>

namespace tlor {

namespace {

struct Insertion {
    Node point;
    std::size_t route;
    std::size_t position;
    double detour_m;
};

class Inserter {
public:
    explicit Inserter(const ImproveRequest& request)
        : r_(request), instance_(request.instance), current_(request.solution),
          max_detour_(request.params.get_double("max_detour_m")), min_fill_(request.params.get_double("min_fill")),
          max_days_(request.instance.attribute("max_days")) {}

    Solution run() {
        route_missing_days();
        Phase phase(r_.report, "insertion");
        count(r_.report, "points_added", 0);
        for (Day day = plan().start(); day < plan().end(); ++day) {
            fill_day(day);
        }
        return std::move(current_);
    }

private:
    const Plan& plan() const { return current_.plan(); }

    SimulationResult simulation() const {
        return simulate(instance_, r_.start_state, plan().start(), plan().horizon(), plan(), instance_.demand());
    }

    void route_missing_days() {
        Phase phase(r_.report, "initial_routing");
        const SimulationResult sim = simulation();
        for (Day day = plan().start(); day < plan().end(); ++day) {
            const auto points = plan().points(day);
            if (!points.empty() && current_.routes(day) == nullptr) {
                current_.set_routes(route(instance_, r_.fleet, day, points, day_loads(sim, plan(), day),
                                          r_.route_method, r_.route_params, r_.weights, r_.report));
            }
        }
    }

    bool usable(Day day, const Route& route) const {
        const auto& nodes = route.nodes;
        if (route.truck < 0 || route.truck >= r_.fleet.truck_count() || !r_.fleet.available(day, route.truck) ||
            nodes.size() < 2 || nodes.front() != instance_.depot() || nodes.back() != instance_.depot()) {
            return false;
        }
        return std::all_of(nodes.begin() + 1, nodes.end() - 1,
                           [&](Node node) { return instance_.is_point(node) && plan().collected(day, node); });
    }

    bool overdue(Day day, Node point) const {
        if (max_days_ == nullptr) {
            return false;
        }
        const double limit = (*max_days_)[static_cast<std::size_t>(point)];
        if (!std::isfinite(limit) || limit <= 0) {
            return false;
        }
        Day last = r_.start_state.last_collection[static_cast<std::size_t>(point)];
        for (Day t = plan().start(); t < day; ++t) {
            if (plan().collected(t, point)) {
                last = t;
            }
        }
        return static_cast<double>(day - last) > limit;
    }

    double load(const SimulationResult& sim, Day day, const Route& route) const {
        const std::set<Node> distinct(route.nodes.begin() + 1, route.nodes.end() - 1);
        double kg = 0;
        for (Node node : distinct) {
            kg += sim.level(day, node);
        }
        return kg;
    }

    double route_work(const Route& route) const {
        const auto& nodes = route.nodes;
        double seconds = 0;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (i + 1 < nodes.size()) {
                seconds += instance_.duration(nodes[i], nodes[i + 1]);
            }
            if (i != 0 && i + 1 != nodes.size()) {
                seconds += instance_.service(nodes[i]);
            }
        }
        return seconds + instance_.service(instance_.depot());
    }

    double truck_work(const std::vector<Route>& routes, TruckId truck) const {
        double seconds = 0;
        for (const Route& route : routes) {
            if (route.truck == truck) {
                seconds += route_work(route);
            }
        }
        return seconds;
    }

    bool within_limits(const SimulationResult& sim, Day day, const std::vector<Route>& routes,
                       const Route& route) const {
        const Truck& truck = r_.fleet.truck(route.truck);
        return load(sim, day, route) <= truck.capacity_kg && truck_work(routes, route.truck) <= truck.max_work_s;
    }

    std::optional<Insertion> cheapest(const SimulationResult& sim, Day day, const std::vector<Route>& routes,
                                      const std::vector<bool>& open, const std::vector<Node>& candidates) const {
        std::vector<double> loads(routes.size());
        std::vector<double> works(routes.size());
        for (std::size_t r = 0; r < routes.size(); ++r) {
            if (open[r]) {
                loads[r] = load(sim, day, routes[r]);
                works[r] = truck_work(routes, routes[r].truck);
            }
        }
        std::optional<Insertion> best;
        for (Node p : candidates) {
            const double kg = sim.level(day, p);
            for (std::size_t r = 0; r < routes.size(); ++r) {
                if (!open[r]) {
                    continue;
                }
                const Truck& truck = r_.fleet.truck(routes[r].truck);
                if (loads[r] + kg > truck.capacity_kg) {
                    continue;
                }
                const auto& nodes = routes[r].nodes;
                for (std::size_t k = 1; k < nodes.size(); ++k) {
                    const Node a = nodes[k - 1];
                    const Node b = nodes[k];
                    const double detour =
                        instance_.distance(a, p) + instance_.distance(p, b) - instance_.distance(a, b);
                    const double extra = instance_.duration(a, p) + instance_.service(p) + instance_.duration(p, b) -
                                         instance_.duration(a, b);
                    if (detour > max_detour_ || works[r] + extra > truck.max_work_s) {
                        continue;
                    }
                    if (!best || detour < best->detour_m) {
                        best = Insertion{p, r, k, detour};
                    }
                }
            }
        }
        return best;
    }

    void fill_day(Day day) {
        const DayRoutes* existing = current_.routes(day);
        if (existing == nullptr || existing->size() == 0) {
            return;
        }
        const SimulationResult sim = simulation();
        std::vector<Route> routes(existing->routes().begin(), existing->routes().end());
        std::set<TruckId> closed;
        for (const Route& route : routes) {
            if (!usable(day, route)) {
                closed.insert(route.truck);
            }
        }
        std::vector<bool> open;
        for (const Route& route : routes) {
            open.push_back(!closed.contains(route.truck));
        }
        std::set<Node> visited;
        for (const Route& route : routes) {
            visited.insert(route.nodes.begin(), route.nodes.end());
        }
        std::vector<Node> candidates;
        for (Node p : instance_.active_points()) {
            if (!plan().collected(day, p) && !visited.contains(p) &&
                sim.level(day, p) >= min_fill_ * instance_.capacity(p) && !overdue(day, p)) {
                candidates.push_back(p);
            }
        }
        std::int64_t added = 0;
        while (const auto best = cheapest(sim, day, routes, open, candidates)) {
            std::erase(candidates, best->point);
            auto& nodes = routes[best->route].nodes;
            const auto at = nodes.begin() + static_cast<std::ptrdiff_t>(best->position);
            nodes.insert(at, best->point);
            if (!within_limits(sim, day, routes, routes[best->route])) {
                nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(best->position));
                continue;
            }
            current_.plan().add(day, best->point);
            ++added;
        }
        if (added == 0) {
            return;
        }
        DayRoutes updated(day);
        for (Route& route : routes) {
            updated.add(std::move(route));
        }
        current_.set_routes(std::move(updated));
        count(r_.report, "points_added", added);
    }

    const ImproveRequest& r_;
    const Instance& instance_;
    Solution current_;
    double max_detour_;
    double min_fill_;
    const std::vector<double>* max_days_;
};

}

Solution improve_insert_nearby(const ImproveRequest& request) { return Inserter(request).run(); }

MethodInfo insert_nearby_info() {
    return MethodInfo{
        "insert_nearby",
        "Adds to each route the uncollected points close to it, as long as capacity and work time still hold",
        {
            {"max_detour_m", ParamType::real, 500.0, 0.0, std::nullopt,
             "Largest extra distance an added point may cost its route, in metres"},
            {"min_fill", ParamType::real, 0.5, 0.0, 1.0, "Predicted fill rate a point must reach that day to be added"},
        },
        true,
    };
}

}
