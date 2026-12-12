#include <doctest/doctest.h>

#include <tlor/steps.hpp>

#include "support/small_arrays.hpp"
#include "support/synthetic.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

using V = std::vector<tlor::Node>;

namespace {

tlor::Params none;

tlor::Fleet fleet_with_days_off(std::vector<tlor::Day> off) {
    std::vector<std::uint8_t> available(14, 1);
    for (tlor::Day d : off) {
        available[static_cast<std::size_t>(2 * d)] = available[static_cast<std::size_t>(2 * d + 1)] = 0;
    }
    return tlor::Fleet(std::vector<tlor::Truck>(2, tlor::Truck{150, 3600}), 7, std::move(available));
}

tlor::Plan run(const tlor::Instance& inst, const tlor::Fleet& fleet, std::int32_t period, tlor::Day until = 6,
               tlor::Report* report = nullptr) {
    return tlor::schedule(inst, fleet, tlor::State::initial(6), 0, period, "frequency", none, none, report, until);
}

V days_of(const tlor::Plan& plan, tlor::Node point) {
    V days;
    for (tlor::Day d = plan.start(); d < plan.end(); ++d) {
        if (plan.collected(d, point)) {
            days.push_back(d);
        }
    }
    return days;
}

nlohmann::json phase(const nlohmann::json& phases, const std::string& name) {
    for (const auto& p : phases) {
        if (p["name"] == name) {
            return p;
        }
    }
    return nullptr;
}

}

TEST_CASE("frequency: pattern of the small instance") {
    auto plan = run(tlor::test::small_instance(), fleet_with_days_off({}), 4);
    CHECK(std::ranges::equal(plan.points(0), V{0, 3}));
    CHECK(std::ranges::equal(plan.points(1), V{2, 3}));
    CHECK(std::ranges::equal(plan.points(2), V{0, 3}));
    CHECK(std::ranges::equal(plan.points(3), V{1, 3}));
}

TEST_CASE("frequency: a point no pattern can serve is collected on every working day") {
    tlor::Report report;
    auto plan = run(tlor::test::small_instance(), fleet_with_days_off({2}), 4, 6, &report);
    CHECK(days_of(plan, 3) == V{0, 1, 3});
    CHECK(days_of(plan, 0) == V{1, 3});
    auto call = nlohmann::json::parse(report.to_json())["calls"][0];
    CHECK(phase(call["phases"], "gaps")["counters"]["unservable_points"] == 1);
    CHECK(phase(call["phases"], "assign")["counters"]["collections"] == static_cast<int>(plan.collection_count()));
}

TEST_CASE("frequency: max_days caps the gap") {
    auto inst = tlor::test::small_instance();
    inst.set_attribute("max_days", {NAN, 2, NAN, NAN, NAN, NAN});
    CHECK(days_of(run(inst, fleet_with_days_off({}), 4), 1).size() == 2);
}

TEST_CASE("frequency: a point with no demand is visited once per period") {
    auto a = small_arrays();
    for (int day = 0; day < a.day_count; ++day) {
        a.demand_kg[static_cast<std::size_t>(day * a.node_count + 1)] = 0;
    }
    tlor::Instance inst(tlor::InstanceData{a.node_count, a.depot, a.day_count, a.distance_m, a.duration_s,
                                           a.service_s, a.capacity_kg, a.active, a.demand_kg});
    CHECK(days_of(run(inst, fleet_with_days_off({}), 4), 1).size() == 1);
}

TEST_CASE("frequency: two equal points land on different days") {
    auto a = small_arrays();
    a.active = {1, 1, 0, 0, 0, 0};
    for (int day = 0; day < a.day_count; ++day) {
        a.demand_kg[static_cast<std::size_t>(day * a.node_count + 1)] = 30;
    }
    tlor::Instance inst(tlor::InstanceData{a.node_count, a.depot, a.day_count, a.distance_m, a.duration_s,
                                           a.service_s, a.capacity_kg, a.active, a.demand_kg});
    auto plan = run(inst, fleet_with_days_off({}), 4);
    CHECK(days_of(plan, 0) == V{0, 2});
    CHECK(days_of(plan, 1) == V{1, 3});
}

TEST_CASE("frequency: a one-day period collects every point") {
    auto plan = run(tlor::test::small_instance(), fleet_with_days_off({}), 1);
    CHECK(std::ranges::equal(plan.points(0), V{0, 1, 2, 3}));
}

TEST_CASE("frequency: every circular gap holds and the result is deterministic") {
    auto inst = tlor::test::small_instance();
    auto fleet = fleet_with_days_off({1});
    auto plan = run(inst, fleet, 7);
    const std::vector<int> gap{2, 7, 4, 1};
    for (tlor::Node point : {0, 1, 2}) {
        auto days = days_of(plan, point);
        REQUIRE_FALSE(days.empty());
        for (std::size_t i = 0; i < days.size(); ++i) {
            const int next = i + 1 < days.size() ? days[i + 1] : days[0] + 7;
            CHECK(next - days[i] <= gap[static_cast<std::size_t>(point)]);
        }
    }
    CHECK(run(inst, fleet, 7) == plan);
}

TEST_CASE("frequency: a point that starts nearly full is visited before it passes its threshold") {
    auto inst = tlor::test::small_instance();
    auto start = tlor::State::initial(6);
    start.level_kg[1] = 70;
    auto plan = tlor::schedule(inst, fleet_with_days_off({}), start, 0, 4, "frequency", none, none, nullptr, 6);
    CHECK(days_of(plan, 1) == V{0});
    CHECK(days_of(run(inst, fleet_with_days_off({}), 4), 1) == V{3});
}

TEST_CASE("frequency: the last collection counts against max_days") {
    auto inst = tlor::test::small_instance();
    inst.set_attribute("max_days", {NAN, 4, NAN, NAN, NAN, NAN});
    auto start = tlor::State::initial(6);
    start.last_collection[1] = 0;
    auto plan = tlor::schedule(inst, fleet_with_days_off({}), start, 2, 4, "frequency", none, none, nullptr, 6);
    const auto days = days_of(plan, 1);
    REQUIRE_FALSE(days.empty());
    CHECK(days.front() <= 4);
}
