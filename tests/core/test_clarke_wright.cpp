#include <doctest/doctest.h>

#include <tlor/check.hpp>
#include <tlor/steps.hpp>

#include "support/synthetic.hpp"
#include <algorithm>
#include <vector>

TEST_CASE("clarke_wright: all ponts visited exactly once") {
    auto instance = tlor::test::small_instance();
    auto fleet = tlor::test::small_fleet();

    const std::vector<tlor::Node> points{0, 1, 2, 3};
    const std::vector<double> loads{60, 20, 40, 100};
    tlor::Params none;
    auto routes = tlor::route(instance, fleet, 1, points, loads, "clarke_wright", none, none, nullptr);
    CHECK(routes.day() == 1);
    CHECK(routes.size() >= 1);

    std::vector<int>visits(4, 0);
    std::vector<double> truck_work(static_cast<std::size_t>(fleet.truck_count()), 0.0);
    for (const auto& route : routes.routes()) {
        REQUIRE(route.nodes.size() >= 3);
        CHECK(route.nodes.front() == instance.depot());
        CHECK(route.nodes.back() == instance.depot());
        double load = 0.0;
        double duration = 0.0;
        for (std::size_t i = 0; i+1 < route.nodes.size(); ++i) {
            duration += instance.duration(route.nodes[i], route.nodes[i+1]);
        }
        for (std::size_t i = 1; i+1 < route.nodes.size(); ++i) {
            const auto p = route.nodes[i];
            REQUIRE(p >= 0);
            REQUIRE(p < 4);
            ++visits[static_cast<std::size_t>(p)];
            load += loads[static_cast<std::size_t>(p)];
            duration += instance.service(p);
        }
        duration += instance.service(instance.depot());

        CHECK(load <= fleet.truck(route.truck).capacity_kg);
        truck_work[static_cast<std::size_t>(route.truck)] += duration;
    }
    for (int count : visits) {
        CHECK(count == 1);
    }
    for (tlor::TruckId t = 0; t < fleet.truck_count(); ++t) {
        CHECK(truck_work[static_cast<std::size_t>(t)] <= fleet.truck(t).max_work_s);
    }
}
