#include "methods/methods.hpp"

#include <tlor/error.hpp>
#include<tlor/report.hpp>
#include <utility>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace tlor {

namespace {

struct Savings {
    Node from;
    Node to;
    double value;
};

struct RouteData {
    std::vector<Node> nodes;
    double load_kg = 0.0;
    double duration_s = 0.0;
};

class ClarkeWright {
public:
    explicit ClarkeWright(const RouteRequest& request) : 
    request_(request), instance_(request.instance), depot_(request.instance.depot()), 
    routes_(request.day){
        if (request_.points.size() != request_.loads_kg.size()) {
            throw Error(Status::invalid_argument, "points and loads must have the same size");
        }
        trucks_ = request_.fleet.available_trucks(request_.day);

        if(trucks_.empty()) {
            for (TruckId t = 0; t < request_.fleet.truck_count(); ++t) {
                trucks_.push_back(t);
            }
        }
        if (trucks_.empty() && !request_.points.empty()) {
            throw Error(Status::infeasible, "No truck available");
        }
    }
    DayRoutes run() {
        Phase phase(request_.report, "construction");
        if (request_.points.empty()) {
            return std::move(routes_);
        }
        initialize_routes();
        compute_savings();
        merge_routes();
        assign_trucks();

        count(request_.report, "savings_created", static_cast<std::int64_t>(savings_.size()));
        count(request_.report, "routes_created", static_cast<std::int64_t>(data_.size()));
    return std::move(routes_);
    }
private:
    double route_duration(const std::vector<Node>& nodes) const {
        double total = 0.0;
        for (std::size_t i=0; i+1 < nodes.size(); ++i) {
            total +=instance_.duration(nodes[i], nodes[i+1]);
        }
        for(std::size_t i = 1; i+1 <nodes.size(); ++i) {
            total += instance_.service(nodes[i]);
        }
        total += instance_.service(depot_);
        return total;
    }
    // double route_load(const std::vector<Node>& nodes) const{
    //     double total = 0.0;
    //     for (std::size_t i = 1; i+1 < nodes.size(); ++i) {
    //         total += loads_[nodes[i]];
    //     }
    //     return total;
    // }
    void initialize_routes() {
        std::vector<bool> seen(static_cast<std::size_t>(instance_.node_count()), false);
        //loads_.assign(static_cast<std::size_t>(instance_.node_count()), 0.0);
        for (std::size_t i = 0; i < request_.points.size(); ++i) {
            const Node p = request_.points[i];
            if(!instance_.is_point(p)) {
                throw Error(Status::invalid_argument, "Invalid collection point");
            }
            if (seen[static_cast<std::size_t>(p)]) {
                throw Error(Status::invalid_argument, "Duplicate collection point");
            }
            seen[static_cast<std::size_t>(p)] = true;
            if (request_.loads_kg[i] < 0.0) {
                throw Error(Status::invalid_argument, "Negative collection load");
            }
            //loads_[static_cast<std::size_t>(p)] = request_.loads_kg[i];
            RouteData route;
            route.nodes = {depot_, p, depot_};
            route.load_kg = request_.loads_kg[i];
            route.duration_s = route_duration(route.nodes);
            data_.push_back(std::move(route));

        }
        for (const auto& route : data_) {
            if (!fits_some_truck(route)) {
                throw Error(Status::infeasible, "A collection point cannot fit in any truck");
            }
        }
    }
    bool fits_some_truck(const RouteData& route) const {
        for (TruckId t : trucks_) {
            const Truck& truck = request_.fleet.truck(t);
            if (route.load_kg <= truck.capacity_kg && route.duration_s <= truck.max_work_s) {
                return true;
            }
        }
        return false;
    }
    void compute_savings() {
        for (Node i : request_.points) {
            for (Node j : request_.points) {
                if ((i == j)) {
                    continue;
                }
                const double saving = instance_.distance(i, depot_) + instance_.distance(depot_, j) - instance_.distance(i, j);
                if (saving > 0.0) {
                    savings_.push_back({i, j, saving});
                }
            }
        }
        std::stable_sort(savings_.begin(), savings_.end(), [](const Savings& a, const Savings& b) {
            if (a.value != b.value){
                return a.value > b.value;
            }
            if (a.from != b.from) {
                return a.from < b.from;
            }
            return a.to < b.to;
        });
    }
    void merge_routes() {
        for (const Savings& saving : savings_) {
            std::size_t first = data_.size();
            std::size_t second = data_.size();
            for (std::size_t r = 0; r < data_.size(); ++r) {
                if (data_[r].nodes.size() > 2 && data_[r].nodes[data_[r].nodes.size() - 2] == saving.from) {
                    first = r;
                    break;
                }
            }
            for (std::size_t r = 0; r < data_.size(); ++r) {
                if (data_[r].nodes.size() > 2 && data_[r].nodes[1] == saving.to) {
                    second = r;
                    break;
                }
            }
            if ((first == data_.size() || second == data_.size() || first == second)) {
                continue;
            }
            const RouteData& a = data_[first];
            const RouteData& b = data_[second];

            RouteData merged;
            merged.nodes = a.nodes;
            merged.nodes.pop_back();
            merged.nodes.insert(merged.nodes.end(), b.nodes.begin() + 1, b.nodes.end());
            merged.load_kg = a.load_kg + b.load_kg;
            merged.duration_s = route_duration(merged.nodes);
            if (!fits_some_truck(merged)) {
                continue;
            }
            data_[first] = std::move(merged);
            data_.erase(data_.begin() + static_cast<std::ptrdiff_t>(second));
        }
    }
    void assign_trucks() {
        std::stable_sort(data_.begin(), data_.end(), [](const RouteData& a, const RouteData& b){
            if (a.duration_s != b.duration_s) {
                return a.duration_s > b.duration_s;
            }
            return a.load_kg > b.load_kg;
        });
    std::vector<double> truck_work(static_cast<std::size_t>(request_.fleet.truck_count()), 0.0);
    for (const RouteData& route : data_) {
        TruckId best_truck = -1;
        double best_work = 0.0;
        for (TruckId t : trucks_) {
            const Truck& truck = request_.fleet.truck(t);
            const double projected = truck_work[static_cast<std::size_t>(t)] + route.duration_s;
            if (route.load_kg > truck.capacity_kg || projected > truck.max_work_s) {
                continue;
            }
        
            if (best_truck == -1 || projected < best_work){
                best_truck = t;
                best_work = projected;
            }
        } 
        if (best_truck == -1) {
            throw Error(Status::infeasible, "The routes cannot be assigned within" "the fleet capacity and working-time limits");
        }
        truck_work[static_cast<std::size_t>(best_truck)] = best_work;
        routes_.add(Route{
            best_truck, route.nodes
        });
        }
    }
const RouteRequest& request_;
const Instance& instance_;
Node depot_;
std::vector<TruckId> trucks_;
//std::vector<double> loads_;
std::vector<RouteData> data_;
std::vector<Savings> savings_;
DayRoutes routes_;
};
}
DayRoutes route_clarke_wright (const RouteRequest& request) {
    return ClarkeWright(request).run();
}
MethodInfo clarke_wright_info() {
    return MethodInfo{"clarke_wright", "Directed Clarke-Wright savings heuristic for capacitated vehicle routing", {}, true
};
}}
