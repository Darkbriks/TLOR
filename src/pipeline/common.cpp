#include "pipeline/common.hpp"

#include <tlor/evaluate.hpp>

#include <algorithm>

namespace tlor::detail {

namespace {

[[noreturn]] void invalid(const std::string& message) { throw Error(Status::invalid_argument, message); }

void record_range(Params& into, const std::string& name, const Fleet& fleet, double Truck::* field) {
    double low = fleet.truck(0).*field;
    double high = low;
    for (TruckId truck = 1; truck < fleet.truck_count(); ++truck) {
        low = std::min(low, fleet.truck(truck).*field);
        high = std::max(high, fleet.truck(truck).*field);
    }
    if (low == high) {
        into.set(name, low);
    } else {
        into.set(name + ".min", low);
        into.set(name + ".max", high);
    }
}

void record_fleet(Params& into, const Fleet& fleet, Day first_day, Day last_day) {
    into.set("fleet.trucks", std::int64_t{fleet.truck_count()});
    record_range(into, "fleet.capacity_kg", fleet, &Truck::capacity_kg);
    record_range(into, "fleet.max_work_s", fleet, &Truck::max_work_s);
    std::int64_t available = 0;
    for (Day day = first_day; day <= last_day; ++day) {
        available += fleet.available_count(day);
    }
    into.set("fleet.available_truck_days", available);
}

}

void validate_run(const Instance& instance, const Fleet& fleet, const State& initial, Day first_day, Day last_day,
                  const Demand* realized, const Params& weights) {
    if (first_day < 0 || last_day < first_day || last_day >= instance.day_count()) {
        invalid("range [" + std::to_string(first_day) + ", " + std::to_string(last_day) + "] is outside the data");
    }
    if (realized != nullptr &&
        (realized->day_count() != instance.day_count() || realized->node_count() != instance.node_count())) {
        invalid("the realized demand does not have the instance's days and nodes");
    }
    if (fleet.day_count() != instance.day_count()) {
        invalid("the fleet does not cover the instance's days");
    }
    validate_state(initial, instance.node_count(), first_day);
    (void)objective(Indicators{}, weights);
}

void prefixed(Params& into, const std::string& prefix, const Params& from) {
    for (const auto& [name, value] : from.values()) {
        into.set(prefix + name, value);
    }
}

void record_shared(Params& into, const Params& weights, const Params& evaluation, const FinalFill& final_fill,
                   const Fleet& fleet, Day first_day, Day last_day) {
    prefixed(into, "weight.", weights);
    record_fleet(into, fleet, first_day, last_day);
    prefixed(into, "evaluation.", evaluation);
    if (!evaluation.contains("low_fill_threshold")) {
        into.set("evaluation.low_fill_threshold", default_low_fill_threshold);
    }
    prefixed(into, "final_fill.", final_fill.to_params());
}

}
