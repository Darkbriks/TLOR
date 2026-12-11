#include <doctest/doctest.h>

#include <tlor/pipeline.hpp>

#include "support/synthetic.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <string>

using tlor::Status;
using tlor::test::status_of;
using V = std::vector<tlor::Node>;

namespace {

tlor::Fleet open_fleet(double capacity_kg = 150, std::vector<tlor::Day> off = {}) {
    std::vector<std::uint8_t> available(14, 1);
    for (tlor::Day d : off) {
        available[static_cast<std::size_t>(2 * d)] = available[static_cast<std::size_t>(2 * d + 1)] = 0;
    }
    return tlor::Fleet(std::vector<tlor::Truck>(2, tlor::Truck{capacity_kg, 3600}), 7, std::move(available));
}

tlor::PeriodicOptions options(tlor::Day first, tlor::Day last, std::int32_t period) {
    tlor::PeriodicOptions o;
    o.first_day = first;
    o.last_day = last;
    o.period = period;
    o.schedule = {"frequency", {}};
    o.route = {"nearest_neighbour", {}};
    o.final_fill.set("enabled", false);
    return o;
}

tlor::State partly_full() {
    tlor::State s = tlor::State::initial(6);
    s.level_kg = {10, 30, 20, 0, 0, 0};
    return s;
}

double points_kg(const tlor::State& s) { return s.level_kg[0] + s.level_kg[1] + s.level_kg[2] + s.level_kg[3]; }

tlor::PeriodicResult run(const tlor::PeriodicOptions& o, const tlor::Fleet& fleet,
                         const tlor::Demand* realized = nullptr, tlor::Report* report = nullptr) {
    auto inst = tlor::test::small_instance();
    return tlor::run_periodic(inst, fleet, tlor::State::initial(6), o, realized, report);
}

}

TEST_CASE("periodic: the solution repeats the pattern") {
    auto result = run(options(0, 6, 4), open_fleet());
    const auto& pattern = result.pattern.plan();
    CHECK(pattern.start() == 0);
    CHECK(pattern.horizon() == 4);
    CHECK(std::ranges::equal(pattern.points(1), V{2, 3}));
    const auto& plan = result.solution.plan();
    CHECK(plan.horizon() == 7);
    for (tlor::Day d = 0; d < 7; ++d) {
        CHECK(std::ranges::equal(plan.points(d), pattern.points(d % 4)));
        const auto* routes = result.solution.routes(d);
        const auto* model = result.pattern.routes(d % 4);
        REQUIRE(routes != nullptr);
        REQUIRE(model != nullptr);
        CHECK(routes->day() == d);
        CHECK(std::ranges::equal(routes->routes(), model->routes()));
    }
    CHECK(result.violations.empty());
    CHECK(result.end_state.last_collection[3] == 6);
}

TEST_CASE("periodic: a later start shifts the pattern days") {
    auto result = run(options(1, 6, 2), open_fleet());
    CHECK(result.pattern.plan().start() == 1);
    CHECK(std::ranges::equal(result.pattern.plan().points(1), V{0, 3}));
    CHECK(std::ranges::equal(result.pattern.plan().points(2), V{1, 2, 3}));
    for (tlor::Day d = 1; d <= 6; ++d) {
        CHECK(std::ranges::equal(result.solution.plan().points(d), result.pattern.plan().points(1 + (d - 1) % 2)));
        CHECK(std::ranges::equal(result.solution.routes(d)->routes(),
                                 result.pattern.routes(1 + (d - 1) % 2)->routes()));
    }
}

TEST_CASE("periodic: routes carry the largest load of any repetition") {
    auto result = run(options(0, 6, 4), open_fleet(120));
    CHECK(result.pattern.routes(1)->size() == 2);
    CHECK(result.pattern.routes(3)->size() == 1);
    CHECK(result.violations.empty());
}

TEST_CASE("periodic: check and evaluation use the realized demand") {
    auto inst = tlor::test::small_instance();
    std::vector<double> more(inst.demand().data().begin(), inst.demand().data().end());
    for (auto& v : more) {
        v *= 1.2;
    }
    tlor::Demand realized(7, 6, more);
    auto result = run(options(0, 6, 4), open_fleet(), &realized);
    auto forecast = run(options(0, 6, 4), open_fleet());
    CHECK(std::ranges::any_of(result.violations, [](const tlor::Violation& v) {
        return v.kind == tlor::ViolationKind::capacity && v.day == 5;
    }));
    CHECK(result.evaluation.total.at("collected_kg") > forecast.evaluation.total.at("collected_kg"));
    CHECK(result.end_state.level_kg[1] > forecast.end_state.level_kg[1]);
}

TEST_CASE("periodic: a day off that repeats is accepted") {
    auto result = run(options(0, 6, 4), open_fleet(150, {1, 5}));
    for (tlor::Day d : {1, 5}) {
        CHECK(result.solution.plan().points(d).empty());
        REQUIRE(result.solution.routes(d) != nullptr);
        CHECK(result.solution.routes(d)->size() == 0);
    }
}

TEST_CASE("periodic: a period equal to the range is the pattern itself") {
    auto result = run(options(0, 6, 7), open_fleet());
    CHECK(result.solution.plan() == result.pattern.plan());
}

TEST_CASE("periodic: invalid settings") {
    CHECK(status_of([] { (void)run(options(0, 6, 0), open_fleet()); }) == Status::invalid_argument);
    CHECK(status_of([] { (void)run(options(0, 6, 8), open_fleet()); }) == Status::invalid_argument);
    CHECK(status_of([] { (void)run(options(0, 7, 4), open_fleet()); }) == Status::invalid_argument);
    try {
        (void)run(options(0, 6, 3), open_fleet(150, {5}));
        FAIL("a fleet that does not repeat was accepted");
    } catch (const tlor::Error& e) {
        CHECK(e.status() == Status::invalid_argument);
        CHECK(std::string(e.what()).find("day 5") != std::string::npos);
    }
    auto unknown = options(0, 6, 4);
    unknown.route.name = "nowhere";
    CHECK(status_of([&] { (void)run(unknown, open_fleet()); }) == Status::unknown_method);
    auto bad = options(0, 6, 4);
    bad.schedule.params.set("threshold", 2.0);
    tlor::Report report;
    CHECK(status_of([&] { (void)run(bad, open_fleet(), nullptr, &report); }) == Status::invalid_param);
    CHECK(nlohmann::json::parse(report.to_json())["calls"].empty());
}

TEST_CASE("periodic: one call record") {
    tlor::Report report;
    (void)run(options(0, 6, 4), open_fleet(), nullptr, &report);
    auto calls = nlohmann::json::parse(report.to_json())["calls"];
    REQUIRE(calls.size() == 1);
    CHECK(calls[0]["step"] == "periodic");
    CHECK(calls[0]["method"] == "frequency+nearest_neighbour");
    auto params = calls[0]["params"];
    CHECK(params["first_day"] == 0);
    CHECK(params["last_day"] == 6);
    CHECK(params["period"] == 4);
    CHECK(params["schedule.threshold"] == 0.85);
    CHECK(params["route.criterion"] == "distance");
    CHECK(params["fleet.trucks"] == 2);
    CHECK(params["fleet.available_truck_days"] == 14);
    CHECK(params["evaluation.low_fill_threshold"] == 0.5);
    CHECK_FALSE(params.contains("horizon"));
    std::vector<std::string> names;
    for (const auto& p : calls[0]["phases"]) {
        names.push_back(p["name"].get<std::string>());
    }
    CHECK(names == std::vector<std::string>{"schedule", "tile_plan", "loads", "route", "tile_routes", "check",
                                            "evaluate", "simulate"});
}

TEST_CASE("periodic: the last days are closed to meet the final fill") {
    auto inst = tlor::test::small_instance();
    auto o = options(0, 6, 4);
    o.final_fill = {};
    o.final_fill.set("max_total_ratio", 0.5);
    auto result = tlor::run_periodic(inst, open_fleet(), partly_full(), o, nullptr, nullptr);
    CHECK(result.violations.empty());
    CHECK(points_kg(result.end_state) <= 30);
    CHECK(std::ranges::equal(result.solution.plan().points(6), V{0, 1, 3}));
    CHECK(std::ranges::equal(result.pattern.plan().points(2), V{0, 3}));
    const auto* routes = result.solution.routes(6);
    REQUIRE(routes != nullptr);
    std::size_t visits = 0;
    for (const auto& r : routes->routes()) {
        visits += r.nodes.size() - 2;
    }
    CHECK(visits == 3);
    o.final_fill.set("enabled", false);
    CHECK(points_kg(tlor::run_periodic(inst, open_fleet(), partly_full(), o, nullptr, nullptr).end_state) > 30);
}

TEST_CASE("periodic: call record holds the final fill settings") {
    auto inst = tlor::test::small_instance();
    auto o = options(0, 6, 4);
    o.final_fill = {};
    tlor::Report report;
    (void)tlor::run_periodic(inst, open_fleet(), partly_full(), o, nullptr, &report);
    auto params = nlohmann::json::parse(report.to_json())["calls"][0]["params"];
    CHECK(params["final_fill.enabled"] == true);
    CHECK(params["final_fill.max_total_ratio"] == 1.0);
}

TEST_CASE("periodic: bad final fill parameters fail before any step") {
    auto o = options(0, 6, 4);
    o.final_fill.set("bogus", 1.0);
    CHECK(status_of([&] { (void)run(o, open_fleet()); }) == Status::invalid_param);
}
