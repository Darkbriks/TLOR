#include <doctest/doctest.h>

#include <tlor/pipeline.hpp>

#include "support/synthetic.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>

using tlor::Status;
using tlor::test::status_of;
using V = std::vector<tlor::Node>;

namespace {

tlor::RollingOptions options(tlor::Day first, tlor::Day last, std::int32_t horizon, std::int32_t step) {
    tlor::RollingOptions o;
    o.first_day = first;
    o.last_day = last;
    o.horizon = horizon;
    o.step = step;
    o.schedule = {"threshold", {}};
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

tlor::RollingResult run_from(const tlor::State& start, const tlor::RollingOptions& o, tlor::Report* report = nullptr) {
    auto inst = tlor::test::small_instance();
    return tlor::run_rolling(inst, tlor::test::small_fleet(), start, o, nullptr, report);
}

tlor::RollingOptions with_final_fill(tlor::Day last, std::int32_t horizon, std::int32_t step) {
    auto o = options(0, last, horizon, step);
    o.final_fill = {};
    return o;
}

tlor::RollingResult run(const tlor::RollingOptions& o, const tlor::Demand* realized = nullptr,
                        tlor::Report* report = nullptr) {
    auto inst = tlor::test::small_instance();
    return tlor::run_rolling(inst, tlor::test::small_fleet(), tlor::State::initial(6), o, realized, report);
}

}

TEST_CASE("rolling: day by day equals the full threshold plan") {
    auto result = run(options(0, 6, 3, 1));
    const auto& plan = result.solution.plan();
    CHECK(plan.start() == 0);
    CHECK(plan.horizon() == 7);
    CHECK(std::ranges::equal(plan.points(0), V{}));
    CHECK(std::ranges::equal(plan.points(1), V{3}));
    CHECK(std::ranges::equal(plan.points(2), V{0}));
    CHECK(std::ranges::equal(plan.points(3), V{3}));
    CHECK(std::ranges::equal(plan.points(4), V{0, 2, 3}));
    CHECK(std::ranges::equal(plan.points(5), V{}));
    CHECK(std::ranges::equal(plan.points(6), V{3}));
    CHECK(result.violations.empty());
    CHECK(result.evaluation.total.at("overflow_point_days") == 0);
    for (tlor::Day day = 0; day < 7; ++day) {
        if (!plan.points(day).empty()) {
            CHECK(result.solution.routes(day) != nullptr);
        }
    }
    CHECK(result.end_state.last_collection[3] == 6);
}

TEST_CASE("rolling: realized demand above the forecast") {
    auto inst = tlor::test::small_instance();
    std::vector<double> more(inst.demand().data().begin(), inst.demand().data().end());
    for (auto& v : more) {
        v *= 1.2;
    }
    tlor::Demand realized(7, 6, more);
    auto result = run(options(0, 6, 3, 1), &realized);
    CHECK_FALSE(result.violations.empty());
    for (const auto& v : result.violations) {
        CHECK((v.kind == tlor::ViolationKind::overflow || v.kind == tlor::ViolationKind::capacity));
    }
    CHECK(result.evaluation.total.at("overflow_point_days") >= 1);
}

TEST_CASE("rolling: improve never worsens a single window") {
    tlor::Params weights;
    weights.set("distance_m", 1.0);
    weights.set("overflow_point_days", 1e6);
    auto plain = options(0, 6, 7, 7);
    plain.weights = weights;
    auto improved = plain;
    improved.improve = tlor::MethodChoice{"shift_day", {}};
    const double without = tlor::objective(run(plain).evaluation.total, weights);
    const double with = tlor::objective(run(improved).evaluation.total, weights);
    CHECK(with <= without);
}

TEST_CASE("rolling: invalid ranges") {
    CHECK(status_of([] { (void)run(options(0, 7, 3, 1)); }) == Status::invalid_argument);
    CHECK(status_of([] { (void)run(options(3, 2, 3, 1)); }) == Status::invalid_argument);
    CHECK(status_of([] { (void)run(options(0, 6, 3, 0)); }) == Status::invalid_argument);
    CHECK(status_of([] { (void)run(options(0, 6, 2, 3)); }) == Status::invalid_argument);
    CHECK(status_of([] { (void)run(options(-1, 6, 3, 1)); }) == Status::invalid_argument);
    tlor::Demand wrong(3, 6, std::vector<double>(18, 1.0));
    CHECK(status_of([&] { (void)run(options(0, 6, 3, 1), &wrong); }) == Status::invalid_argument);
}

TEST_CASE("rolling: one call record") {
    tlor::Report report;
    auto o = options(0, 6, 3, 1);
    o.check_each_step = true;
    (void)run(o, nullptr, &report);
    auto j = nlohmann::json::parse(report.to_json());
    REQUIRE(j["calls"].size() == 1);
    auto call = j["calls"][0];
    CHECK(call["step"] == "rolling");
    CHECK(call["method"] == "threshold+nearest_neighbour");
    CHECK(call["params"]["horizon"] == 3);
    CHECK(call["status"] == "ok");
    CHECK(call["indicators"]["overflow_point_days"] == 0.0);
    nlohmann::json schedule;
    for (const auto& p : call["phases"]) {
        if (p["name"] == "schedule") {
            schedule = p;
        }
    }
    REQUIRE_FALSE(schedule.is_null());
    CHECK(schedule["children"][0]["name"] == "call:schedule/threshold");
    CHECK(schedule["children"][0]["count"] == 7);
}

TEST_CASE("rolling: call record holds method parameters, weights and seed") {
    auto o = options(0, 6, 7, 7);
    o.route.params.set("criterion", std::string("duration"));
    tlor::Params improve;
    improve.set("max_iterations", std::int64_t{5});
    improve.set("seed", std::int64_t{3});
    o.improve = tlor::MethodChoice{"shift_day", improve};
    o.weights.set("distance_m", 1.0);
    tlor::Report report;
    (void)run(o, nullptr, &report);
    auto call = nlohmann::json::parse(report.to_json())["calls"][0];
    CHECK(call["method"] == "threshold+nearest_neighbour+shift_day");
    CHECK(call["params"]["schedule.threshold"] == 0.85);
    CHECK(call["params"]["route.criterion"] == "duration");
    CHECK(call["params"]["improve.max_iterations"] == 5);
    CHECK(call["params"]["improve.max_shift"] == 1);
    CHECK(call["params"]["weight.distance_m"] == 1.0);
    CHECK(call["seed"] == 3);
}

TEST_CASE("rolling: call record holds fleet and evaluation settings") {
    tlor::Report report;
    (void)run(options(0, 6, 3, 1), nullptr, &report);
    auto params = nlohmann::json::parse(report.to_json())["calls"][0]["params"];
    CHECK(params["fleet.trucks"] == 2);
    CHECK(params["fleet.capacity_kg"] == 150.0);
    CHECK(params["fleet.max_work_s"] == 3600.0);
    CHECK(params["fleet.available_truck_days"] == 12);
    CHECK(params["evaluation.low_fill_threshold"] == 0.5);
    CHECK_FALSE(params.contains("fleet.capacity_kg.min"));
}

TEST_CASE("rolling: recorded settings follow the planned days and given evaluation parameters") {
    auto o = options(0, 4, 3, 1);
    o.evaluation.set("low_fill_threshold", 0.3);
    tlor::Report report;
    (void)run(o, nullptr, &report);
    auto params = nlohmann::json::parse(report.to_json())["calls"][0]["params"];
    CHECK(params["fleet.available_truck_days"] == 10);
    CHECK(params["evaluation.low_fill_threshold"] == 0.3);
}

TEST_CASE("rolling: a mixed fleet records its range") {
    auto inst = tlor::test::small_instance();
    tlor::Fleet fleet({tlor::Truck{150, 3600}, tlor::Truck{200, 7200}}, 7, {});
    tlor::Report report;
    (void)tlor::run_rolling(inst, fleet, tlor::State::initial(6), options(0, 6, 3, 1), nullptr, &report);
    auto params = nlohmann::json::parse(report.to_json())["calls"][0]["params"];
    CHECK(params["fleet.capacity_kg.min"] == 150.0);
    CHECK(params["fleet.capacity_kg.max"] == 200.0);
    CHECK(params["fleet.max_work_s.min"] == 3600.0);
    CHECK(params["fleet.max_work_s.max"] == 7200.0);
    CHECK(params["fleet.available_truck_days"] == 14);
    CHECK_FALSE(params.contains("fleet.capacity_kg"));
}

TEST_CASE("rolling: bad method parameters fail before any step") {
    auto o = options(0, 6, 3, 1);
    o.schedule.params.set("threshold", 2.0);
    tlor::Report report;
    CHECK(status_of([&] { (void)run(o, nullptr, &report); }) == Status::invalid_param);
    CHECK(nlohmann::json::parse(report.to_json())["calls"].empty());
    auto unknown = options(0, 6, 3, 1);
    unknown.route = {"nope", {}};
    CHECK(status_of([&] { (void)run(unknown); }) == Status::unknown_method);
    auto weights = options(0, 6, 3, 1);
    weights.weights.set("distance_km", 1.0);
    CHECK(status_of([&] { (void)run(weights); }) == Status::invalid_param);
}

TEST_CASE("rolling: leaves no more waste than at the start") {
    auto o = with_final_fill(6, 3, 1);
    auto result = run_from(partly_full(), o);
    CHECK(result.violations.empty());
    CHECK(points_kg(result.end_state) <= 60);
    CHECK(result.evaluation.total.at("final_kg") == doctest::Approx(points_kg(result.end_state)));
    o.final_fill.set("enabled", false);
    CHECK(points_kg(run_from(partly_full(), o).end_state) > 60);
}

TEST_CASE("rolling: no point is left above its final limit") {
    auto o = with_final_fill(6, 3, 1);
    o.final_fill.set("max_total_ratio", 100.0);
    o.final_fill.set("max_fill", 0.3);
    auto result = run_from(partly_full(), o);
    CHECK(result.violations.empty());
    for (tlor::Node p = 0; p < 4; ++p) {
        CHECK(result.end_state.level_kg[static_cast<std::size_t>(p)] <= 30);
    }
}

TEST_CASE("rolling: the closing collections fall on working days") {
    auto o = with_final_fill(5, 3, 1);
    o.final_fill.set("max_total_ratio", 2.0);
    auto result = run_from(partly_full(), o);
    CHECK(result.violations.empty());
    CHECK(points_kg(result.end_state) <= 120);
    CHECK(result.solution.plan().points(5).empty());
    o.final_fill.set("max_total_ratio", 1.0);
    auto short_of = run_from(partly_full(), o);
    REQUIRE(short_of.violations.size() == 1);
    CHECK(short_of.violations[0].kind == tlor::ViolationKind::final_total);
    CHECK(short_of.violations[0].day == 5);
}

TEST_CASE("rolling: an improved run still meets the final fill") {
    auto o = with_final_fill(6, 7, 7);
    o.weights.set("distance_m", 1.0);
    o.weights.set("overflow_point_days", 1e6);
    o.improve = tlor::MethodChoice{"shift_day", {}};
    auto result = run_from(partly_full(), o);
    CHECK(result.violations.empty());
    CHECK(points_kg(result.end_state) <= 60);
}

TEST_CASE("rolling: call record holds the final fill settings") {
    tlor::Report report;
    auto o = with_final_fill(6, 3, 1);
    o.final_fill.set("max_fill", 0.9);
    (void)run_from(partly_full(), o, &report);
    auto params = nlohmann::json::parse(report.to_json())["calls"][0]["params"];
    CHECK(params["final_fill.enabled"] == true);
    CHECK(params["final_fill.max_total_ratio"] == 1.0);
    CHECK(params["final_fill.max_fill"] == 0.9);
    CHECK(params["final_fill.below_threshold"] == true);
}

TEST_CASE("rolling: bad final fill parameters fail before any step") {
    auto o = with_final_fill(6, 3, 1);
    o.final_fill.set("max_fill", -1.0);
    tlor::Report report;
    CHECK(status_of([&] { (void)run_from(partly_full(), o, &report); }) == Status::invalid_param);
    CHECK(nlohmann::json::parse(report.to_json())["calls"].empty());
}

TEST_CASE("rolling: closing collections move to earlier days when the trucks are full") {
    auto inst = tlor::test::small_instance();
    std::vector<std::uint8_t> available(14, 1);
    available[10] = available[11] = 0;
    available[13] = 0;
    tlor::Fleet fleet(std::vector<tlor::Truck>(2, tlor::Truck{160, 3600}), 7, std::move(available));
    auto result = tlor::run_rolling(inst, fleet, partly_full(), with_final_fill(6, 3, 1), nullptr, nullptr);
    CHECK(result.violations.empty());
    CHECK(points_kg(result.end_state) <= 60);
    CHECK(std::ranges::equal(result.solution.plan().points(4), V{0, 1, 2, 3}));
    CHECK(std::ranges::equal(result.solution.plan().points(6), V{0, 3}));
}
