#include <doctest/doctest.h>

#include <tlor/check.hpp>
#include <tlor/simulate.hpp>
#include <tlor/steps.hpp>

#include "support/synthetic.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <map>

namespace {

tlor::Params none;

tlor::State start_state() {
    auto start = tlor::State::initial(6);
    start.level_kg[1] = 60;
    return start;
}

tlor::Solution one_day(tlor::Day day = 0) {
    tlor::Plan plan(day, 1);
    plan.add(day, 0);
    return tlor::Solution(plan);
}

tlor::Solution run(const tlor::Solution& input, const tlor::Fleet& fleet, const tlor::Params& params = none,
                   const tlor::State& start = start_state(), tlor::Report* report = nullptr) {
    auto inst = tlor::test::small_instance();
    return tlor::improve(inst, fleet, start, input, "nearest_neighbour", none, "insert_nearby", params, none, report);
}

std::vector<tlor::Node> nodes(const tlor::Solution& solution, tlor::Day day) {
    REQUIRE(solution.routes(day) != nullptr);
    REQUIRE(solution.routes(day)->size() == 1);
    return solution.routes(day)->routes()[0].nodes;
}

std::map<tlor::ViolationKind, int> violations(const tlor::Solution& solution, const tlor::Fleet& fleet,
                                              const tlor::State& start) {
    auto inst = tlor::test::small_instance();
    std::map<tlor::ViolationKind, int> kinds;
    for (const auto& v : tlor::check(inst, fleet, start, solution, inst.demand())) {
        ++kinds[v.kind];
    }
    return kinds;
}

}

TEST_CASE("insert_nearby: adds the closest points while they fit") {
    tlor::Report report;
    auto fleet = tlor::test::small_fleet();
    auto result = run(one_day(), fleet, none, start_state(), &report);
    CHECK(nodes(result, 0) == std::vector<tlor::Node>{5, 0, 1, 3, 5});
    CHECK(result.plan().points(0).size() == 3);
    CHECK(violations(result, fleet, start_state()).empty());
    auto call = nlohmann::json::parse(report.to_json())["calls"][0];
    bool found = false;
    for (const auto& phase : call["phases"]) {
        if (phase["name"] == "insertion") {
            CHECK(phase["counters"]["points_added"] == 2);
            found = true;
        }
    }
    CHECK(found);
}

TEST_CASE("insert_nearby: stops at the truck capacity") {
    auto result = run(one_day(), tlor::test::small_fleet(140));
    CHECK(nodes(result, 0) == std::vector<tlor::Node>{5, 0, 1, 5});
    CHECK_FALSE(result.plan().collected(0, 3));
}

TEST_CASE("insert_nearby: stops at the work time") {
    auto exact = run(one_day(), tlor::test::small_fleet(150, 285));
    CHECK(nodes(exact, 0) == std::vector<tlor::Node>{5, 0, 1, 5});
    auto short_day = run(one_day(), tlor::test::small_fleet(150, 284));
    CHECK(nodes(short_day, 0) == std::vector<tlor::Node>{5, 0, 5});
    CHECK(short_day.plan() == one_day().plan());
}

TEST_CASE("insert_nearby: leaves points beyond the detour") {
    tlor::Params params;
    params.set("max_detour_m", 199.0);
    auto result = run(one_day(), tlor::test::small_fleet(), params);
    CHECK(result.plan() == one_day().plan());
    CHECK(nodes(result, 0) == std::vector<tlor::Node>{5, 0, 5});
}

TEST_CASE("insert_nearby: leaves points below min_fill") {
    tlor::Params params;
    params.set("min_fill", 0.75);
    auto result = run(one_day(), tlor::test::small_fleet(), params);
    CHECK(result.plan() == one_day().plan());
}

TEST_CASE("insert_nearby: never adds to a route of an unavailable truck") {
    auto result = run(one_day(5), tlor::test::small_fleet());
    CHECK(result.plan() == one_day(5).plan());
    CHECK(nodes(result, 5) == std::vector<tlor::Node>{5, 0, 5});
}

TEST_CASE("insert_nearby: never adds a point another route already visits") {
    tlor::Plan plan(0, 1);
    plan.add(0, 0);
    plan.add(0, 2);
    tlor::Solution input(plan);
    tlor::DayRoutes routes(0);
    routes.add(tlor::Route{0, {5, 0, 1, 5}});
    routes.add(tlor::Route{1, {5, 2, 5}});
    input.set_routes(routes);
    tlor::Params params;
    params.set("min_fill", 0.6);
    auto result = run(input, tlor::test::small_fleet(), params);
    CHECK(result.plan() == plan);
    CHECK(*result.routes(0) == routes);
}

TEST_CASE("insert_nearby: skips a point already past its max_days") {
    auto added = [](double max_days) {
        auto inst = tlor::test::small_instance();
        inst.set_attribute("max_days", {NAN, max_days, NAN, NAN, NAN, NAN});
        auto start = start_state();
        start.last_collection[1] = 0;
        auto result = tlor::improve(inst, tlor::test::small_fleet(), start, one_day(3), "nearest_neighbour", none,
                                    "insert_nearby", none, none, nullptr);
        return result.plan().collected(3, 1);
    };
    CHECK(added(3));
    CHECK_FALSE(added(2));
}

TEST_CASE("insert_nearby: adds no violation") {
    auto inst = tlor::test::small_instance();
    auto fleet = tlor::test::small_fleet(150, 600, 1);
    auto start = tlor::State::initial(6);
    tlor::Plan plan = tlor::schedule(inst, fleet, start, 0, 7, "threshold", none, none, nullptr);
    tlor::Solution input(plan);
    auto sim = tlor::simulate(inst, start, 0, 7, plan, inst.demand());
    for (tlor::Day day = 0; day < 7; ++day) {
        if (!plan.points(day).empty()) {
            input.set_routes(tlor::route(inst, fleet, day, plan.points(day), tlor::day_loads(sim, plan, day),
                                         "nearest_neighbour", none, none, nullptr));
        }
    }
    tlor::Params params;
    params.set("max_detour_m", 1e9);
    params.set("min_fill", 0.0);
    auto result = tlor::improve(inst, fleet, start, input, "nearest_neighbour", none, "insert_nearby", params, none,
                                nullptr);
    CHECK(result.plan().collection_count() > plan.collection_count());
    const auto before = violations(input, fleet, start);
    for (const auto& [kind, n] : violations(result, fleet, start)) {
        CAPTURE(tlor::to_string(kind));
        CHECK(n <= (before.contains(kind) ? before.at(kind) : 0));
    }
}

TEST_CASE("insert_nearby: routes every planned day") {
    tlor::Plan plan(0, 2);
    plan.add(0, 0);
    plan.add(1, 1);
    tlor::Params params;
    params.set("max_detour_m", 0.0);
    auto result = run(tlor::Solution(plan), tlor::test::small_fleet(), params);
    CHECK(result.plan() == plan);
    CHECK(nodes(result, 0) == std::vector<tlor::Node>{5, 0, 5});
    CHECK(nodes(result, 1) == std::vector<tlor::Node>{5, 1, 5});
}
