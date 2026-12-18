#include <doctest/doctest.h>

#include <tlor/steps.hpp>

#include "support/synthetic.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <vector>

namespace {

constexpr int points = 6;
constexpr int depot = 6;
constexpr int days = 14;

tlor::Params none;

tlor::Instance alex_instance(double daily_kg = 0) {
    const double D[points][points]{
        {0, 4, 8, 7, 3, 6}, {4, 0, 5, 6, 7, 4}, {8, 5, 0, 3, 6, 9},
        {7, 6, 3, 0, 5, 2}, {3, 7, 6, 5, 0, 4}, {6, 4, 9, 2, 4, 0},
    };
    tlor::InstanceData data{.node_count = points + 1, .depot = depot, .day_count = days};
    for (int i = 0; i <= points; ++i) {
        for (int j = 0; j <= points; ++j) {
            const double d = i == depot || j == depot ? (i == j ? 0.0 : 1.0) : D[i][j];
            data.distance_m.push_back(d);
            data.duration_s.push_back(d);
        }
    }
    data.service_s.assign(points + 1, 60);
    data.capacity_kg.assign(points, 100);
    data.capacity_kg.push_back(0);
    data.active.assign(points, 1);
    data.active.push_back(0);
    for (int day = 0; day < days; ++day) {
        for (int node = 0; node <= points; ++node) {
            data.demand_kg.push_back(node == depot ? 0 : daily_kg);
        }
    }
    tlor::Instance inst(std::move(data));
    inst.set_attribute("max_days", {4, 3, 5, 4, 3, 5, NAN});
    return inst;
}

tlor::Instance scattered_instance(int count) {
    std::vector<double> x;
    std::vector<double> y;
    std::uint32_t state = 12345;
    const auto next = [&state] {
        state = state * 1103515245u + 12345u;
        return static_cast<double>((state >> 16) % 1000);
    };
    for (int i = 0; i <= count; ++i) {
        x.push_back(next());
        y.push_back(next());
    }
    tlor::InstanceData data{.node_count = count + 1, .depot = count, .day_count = days};
    for (int i = 0; i <= count; ++i) {
        for (int j = 0; j <= count; ++j) {
            const auto a = static_cast<std::size_t>(i);
            const auto b = static_cast<std::size_t>(j);
            const double d = std::round(std::hypot(x[a] - x[b], y[a] - y[b]));
            data.distance_m.push_back(d);
            data.duration_s.push_back(d);
        }
    }
    data.service_s.assign(static_cast<std::size_t>(count + 1), 60);
    data.capacity_kg.assign(static_cast<std::size_t>(count), 100);
    data.capacity_kg.push_back(0);
    data.active.assign(static_cast<std::size_t>(count), 1);
    data.active.push_back(0);
    data.demand_kg.assign(static_cast<std::size_t>(days * (count + 1)), 0);
    return tlor::Instance(std::move(data));
}

tlor::Fleet fleet_off(std::vector<tlor::Day> off) {
    std::vector<std::uint8_t> available(days, 1);
    for (tlor::Day d : off) {
        available[static_cast<std::size_t>(d)] = 0;
    }
    return tlor::Fleet({tlor::Truck{1000, 28800}}, days, std::move(available));
}

tlor::Fleet weekends_from_monday() { return fleet_off({5, 6, 12, 13}); }

tlor::Plan run(const tlor::Instance& inst, const tlor::Fleet& fleet, std::int32_t horizon = 7,
               tlor::Day until = 6, tlor::Report* report = nullptr, const tlor::Params& params = none) {
    return tlor::schedule(inst, fleet, tlor::State::initial(points + 1), 0, horizon, "weekly_proximity", params, none,
                          report, until);
}

tlor::Plan run2(const tlor::Instance& inst, const tlor::Fleet& fleet) {
    return tlor::schedule(inst, fleet, tlor::State::initial(points + 1), 0, 7, "weekly_balanced", none, none, nullptr, 6);
}

tlor::Plan run3(const tlor::Instance& inst, const tlor::Fleet& fleet) {
    return tlor::schedule(inst, fleet, tlor::State::initial(points + 1), 0, 7, "week_policy3", none, none, nullptr, 6);
}

std::vector<tlor::Day> days_of(const tlor::Plan& plan, tlor::Node point) {
    std::vector<tlor::Day> found;
    for (tlor::Day d = plan.start(); d < plan.end(); ++d) {
        if (plan.collected(d, point)) {
            found.push_back(d);
        }
    }
    return found;
}

int longest_cyclic_gap(const std::vector<tlor::Day>& visits) {
    int longest = visits.front() + 7 - visits.back();
    for (std::size_t i = 1; i < visits.size(); ++i) {
        longest = std::max(longest, visits[i] - visits[i - 1]);
    }
    return longest;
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

TEST_CASE("weekly_proximity: example of the original program") {
    const std::vector<int> dur_max{3, 2, 4, 3, 2, 4};
    const auto plan = run(alex_instance(), weekends_from_monday());
    CHECK(plan.points(5).empty());
    CHECK(plan.points(6).empty());
    for (int point = 0; point < points; ++point) {
        const auto visits = days_of(plan, point);
        REQUIRE_FALSE(visits.empty());
        CHECK(longest_cyclic_gap(visits) <= dur_max[static_cast<std::size_t>(point)] + 1);
    }
    CHECK(plan.collection_count() == 14);
}

TEST_CASE("weekly_balanced: minimizes the maximum number of tasks per day") {
    const std::vector<int> dur_max{3, 2, 4, 3, 2, 4};
    const auto plan = run2(alex_instance(), weekends_from_monday());
    int maximum_daily_tasks = 0;
    for (tlor::Day day = 0; day < 5; ++day) {
        maximum_daily_tasks = std::max(maximum_daily_tasks, static_cast<int>(plan.points(day).size()));
    }
    CHECK(maximum_daily_tasks == 3);
    CHECK(plan.points(5).empty());
    CHECK(plan.points(6).empty());
    for (int point = 0; point < points; ++point) {
        CHECK(longest_cyclic_gap(days_of(plan, point)) <= dur_max[static_cast<std::size_t>(point)] + 1);
    }
}

TEST_CASE("week_policy3: minimizes the maximum number of clusters per day") {
    auto inst = alex_instance();
    inst.set_attribute("cluster_id", {1, 1, 2, 1, 1, 2, NAN});
    const auto plan = run3(inst, weekends_from_monday());
    const std::vector<int> cluster_ids{1, 1, 2, 1, 1, 2};
    int maximum_daily_clusters = 0;
    for (tlor::Day day = 0; day < 5; ++day) {
        std::set<int> used_clusters;
        for (const tlor::Node point : plan.points(day)) {
            used_clusters.insert(cluster_ids[static_cast<std::size_t>(point)]);
        }
        maximum_daily_clusters = std::max(maximum_daily_clusters, static_cast<int>(used_clusters.size()));
    }
    CHECK(maximum_daily_clusters == 2);
    CHECK(plan.points(5).empty());
    CHECK(plan.points(6).empty());
    const std::vector<int> dur_max{3, 2, 4, 3, 2, 4};
    for (int point = 0; point < points; ++point) {
        CHECK(longest_cyclic_gap(days_of(plan, point)) <= dur_max[static_cast<std::size_t>(point)] + 1);
    }
}

TEST_CASE("week_policy3: requires cluster ids for active points") {
    CHECK(tlor::test::status_of([&] { (void)run3(alex_instance(), weekends_from_monday()); }) ==
          tlor::Status::invalid_argument);
}

TEST_CASE("week_policy3: minimizes the maximum number of clusters per day") {
    auto inst = alex_instance();
    inst.set_attribute("cluster_id", {1, 1, 2, 1, 1, 2, NAN});
    const auto plan = run3(inst, weekends_from_monday());
    const std::vector<int> cluster_ids{1, 1, 2, 1, 1, 2};
    int maximum_daily_clusters = 0;
    for (tlor::Day day = 0; day < 5; ++day) {
        std::set<int> used_clusters;
        for (const tlor::Node point : plan.points(day)) {
            used_clusters.insert(cluster_ids[static_cast<std::size_t>(point)]);
        }
        maximum_daily_clusters = std::max(maximum_daily_clusters, static_cast<int>(used_clusters.size()));
    }
    CHECK(maximum_daily_clusters == 2);
    CHECK(plan.points(5).empty());
    CHECK(plan.points(6).empty());
    const std::vector<int> dur_max{3, 2, 4, 3, 2, 4};
    for (int point = 0; point < points; ++point) {
        CHECK(longest_cyclic_gap(days_of(plan, point)) <= dur_max[static_cast<std::size_t>(point)] + 1);
    }
}

TEST_CASE("week_policy3: requires cluster ids for active points") {
    CHECK(tlor::test::status_of([&] { (void)run3(alex_instance(), weekends_from_monday()); }) ==
          tlor::Status::invalid_argument);
}

TEST_CASE("weekly_balanced: keeps the fewest visits among the most balanced weeks") {
    auto inst = scattered_instance(3);
    inst.set_attribute("max_days", {3, 4, 5, NAN});
    const auto plan = tlor::schedule(inst, weekends_from_monday(), tlor::State::initial(4), 0, 7, "weekly_balanced", none,
                                     none, nullptr, 6);
    std::size_t busiest = 0;
    for (tlor::Day day = 0; day < 7; ++day) {
        busiest = std::max(busiest, plan.points(day).size());
    }
    CHECK(busiest == 2);
    CHECK(plan.collection_count() == 7);
}

TEST_CASE("weekly_proximity: the two days off follow the fleet") {
    const auto plan = run(alex_instance(), fleet_off({1, 2, 8, 9}));
    CHECK(plan.points(1).empty());
    CHECK(plan.points(2).empty());
    CHECK(plan.collection_count() == 14);
}

TEST_CASE("weekly_proximity: the pattern is repeated over a longer horizon") {
    const auto plan = run(alex_instance(), weekends_from_monday(), 14, 13);
    for (tlor::Day d = 0; d < 7; ++d) {
        CHECK(std::ranges::equal(plan.points(d), plan.points(d + 7)));
    }
}

TEST_CASE("weekly_proximity: demand shortens the gaps and a point needing daily visits is unservable") {
    tlor::Report report;
    tlor::Params params;
    params.set("threshold", 0.5);
    params.set("use_point_threshold", false);
    const auto plan = run(alex_instance(30), weekends_from_monday(), 7, 6, &report, params);
    for (int point = 0; point < points; ++point) {
        CHECK(longest_cyclic_gap(days_of(plan, point)) <= 3);
    }
    auto call = nlohmann::json::parse(report.to_json())["calls"][0];
    CHECK(phase(call["phases"], "dur_max")["counters"]["unservable_points"] == points);
    CHECK(phase(call["phases"], "solve")["counters"]["collections"] == plan.collection_count());
}

TEST_CASE("weekly_proximity: a fleet working every day gets visits on all seven days") {
    tlor::Report report;
    tlor::Params params;
    params.set("threshold", 0.5);
    params.set("use_point_threshold", false);
    const auto plan = run(alex_instance(30), fleet_off({}), 7, 6, &report, params);
    for (tlor::Day d = 0; d < 7; ++d) {
        CHECK(plan.points(d).size() == static_cast<std::size_t>(points));
    }
    auto call = nlohmann::json::parse(report.to_json())["calls"][0];
    CHECK(phase(call["phases"], "dur_max")["counters"]["unservable_points"] == 0);
}

TEST_CASE("weekly_proximity: time_limit_s sets the search time and must be positive") {
    tlor::Params params;
    params.set("time_limit_s", 5.0);
    CHECK(run(alex_instance(), weekends_from_monday(), 7, 6, nullptr, params).collection_count() == 14);
    params.set("time_limit_s", 0.0);
    CHECK(tlor::test::status_of([&] { run(alex_instance(), weekends_from_monday(), 7, 6, nullptr, params); }) ==
          tlor::Status::invalid_param);
}

TEST_CASE("weekly_proximity: the same seed gives the same plan") {
    const auto inst = scattered_instance(40);
    const auto fleet = weekends_from_monday();
    tlor::Params params;
    params.set("time_limit_s", 0.2);
    params.set("seed", std::int64_t{3});
    const auto plan = [&] {
        return tlor::schedule(inst, fleet, tlor::State::initial(41), 0, 7, "weekly_proximity", params, none, nullptr, 6);
    };
    const tlor::Plan first = plan();
    CHECK(first.collection_count() == 40);
    CHECK(plan() == first);
    params.set("seed", std::int64_t{-1});
    CHECK(tlor::test::status_of(plan) == tlor::Status::invalid_param);
}

TEST_CASE("weekly_proximity: rejects a repeated plan that is not whole weeks") {
    CHECK(tlor::test::status_of([] { run(alex_instance(), fleet_off({}), 5, 13); }) ==
          tlor::Status::invalid_argument);
}

TEST_CASE("weekly_proximity: rejects days off that are not two consecutive days a week") {
    CHECK(tlor::test::status_of([] { run(alex_instance(), fleet_off({1, 3})); }) == tlor::Status::invalid_argument);
}
